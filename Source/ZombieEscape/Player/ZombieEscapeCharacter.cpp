// Copyright Epic Games, Inc. All Rights Reserved.

#include "Player/ZombieEscapeCharacter.h"

#include "Core/ZombieEscapeGameInstance.h"

#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/HealthComponent.h"
#include "Core/ZombieEscapeGameMode.h"
#include "EnhancedInputComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Levels/DungeonGenerator.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameFeedback.h"
#include "Engine/StaticMesh.h"
#include "Items/PickupBase.h"
#include "Player/CameraFeedbackComponent.h"
#include "Player/PlayerAnimInstance.h"
#include "Player/PlayerStatsComponent.h"
#include "Weapons/Dynamite.h"
#include "Weapons/WeaponBase.h"
#include "UObject/ConstructorHelpers.h"
#include "Weapons/WeaponData.h"
#include "Weapons/WeaponInventoryComponent.h"
#include "ZombieEscape.h"

namespace
{
	constexpr float AimInputThresholdSq = 0.2f * 0.2f;
}

AZombieEscapeCharacter::AZombieEscapeCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);

	// The camera never follows the character's rotation.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 720.f, 0.f);
	Movement->bConstrainToPlane = true;
	Movement->bSnapToPlaneAtStart = true;
	Movement->MaxWalkSpeed = 500.f;
	Movement->BrakingDecelerationWalking = 2500.f;
	Movement->GroundFriction = 10.f;

	// POLYGON Explorer Kit characters, imported onto the UE4 mannequin skeleton by
	// Tools/Python/setup_player_explorer.py, so they share the zombies' locomotion AnimBP.
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> ExplorerMale(TEXT("/Game/Player/Meshes/SK_Explorer_Male_01.SK_Explorer_Male_01"));
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> ExplorerFemale(TEXT("/Game/Player/Meshes/SK_Explorer_Female_01.SK_Explorer_Female_01"));

	// The Explorer bodies are bald: hair and hats are separate pack meshes, modelled for Synty's SOC_head socket.
	auto FindAttachment = [](const TCHAR* Name) -> UStaticMesh*
	{
		const FString Path = FString::Printf(TEXT("/Game/PolygonExplorers/Meshes/Character/Attachments/%s.%s"), Name, Name);
		return ConstructorHelpers::FObjectFinderOptional<UStaticMesh>(*Path).Get();
	};
	// Each attachment: { mesh name, socket }.
	auto MakeModel = [&](USkeletalMesh* BodyMesh, std::initializer_list<TPair<const TCHAR*, const TCHAR*>> AttachmentSpecs)
	{
		FPlayerModel Model;
		Model.Mesh = BodyMesh;
		for (const TPair<const TCHAR*, const TCHAR*>& Spec : AttachmentSpecs)
		{
			FPlayerAttachment Attachment;
			Attachment.Mesh = FindAttachment(Spec.Key);
			Attachment.Socket = Spec.Value;
			Model.Attachments.Add(Attachment);
		}
		return Model;
	};
	PlayerModels = {
		MakeModel(ExplorerMale.Object, {
			{ TEXT("SM_Chr_Attach_Hair_Male_Hat_01"), TEXT("SOC_head") },
			{ TEXT("SM_Chr_Attach_Hat_Male_01"), TEXT("SOC_head") },
			{ TEXT("SM_Chr_Attach_Backpack_01"), TEXT("SOC_spine_03") } }),
		MakeModel(ExplorerFemale.Object, {
			{ TEXT("SM_Chr_Attach_Hair_Female_Hat_01"), TEXT("SOC_head") },
			{ TEXT("SM_Chr_Attach_Hat_Female_01"), TEXT("SOC_head") } })
	};
	if (ExplorerMale.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(ExplorerMale.Object);
	}
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -96.f)); // Mesh origin is at the feet.
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f)); // Mesh faces +Y, actor faces +X.

	// Native animation: legs follow the movement direction while the body faces the aim.
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	GetMesh()->SetAnimInstanceClass(UPlayerAnimInstance::StaticClass());

	// Fixed overhead camera: absolute rotation so it never turns with the character.
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->SetUsingAbsoluteRotation(true);
	// Absolute location too: UpdateCamera places it over the current room.
	CameraBoom->SetUsingAbsoluteLocation(true);
	// Pitch, yaw, arm length, framing offset, lens and lag come from the Camera|Style properties (ApplyCameraStyle).
	CameraBoom->SetRelativeRotation(FRotator(CameraPitch, CameraYaw, 0.f));
	CameraBoom->TargetArmLength = CameraArmLength;
	CameraBoom->bDoCollisionTest = false;
	CameraBoom->bInheritPitch = false;
	CameraBoom->bInheritYaw = false;
	CameraBoom->bInheritRoll = false;

	TopDownCameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("TopDownCamera"));
	TopDownCameraComponent->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	TopDownCameraComponent->bUsePawnControlRotation = false;
	TopDownCameraComponent->SetFieldOfView(CameraFieldOfView);

	HealthComponent = CreateDefaultSubobject<UHealthComponent>(TEXT("HealthComponent"));
	HealthComponent->SetInvulnerabilityAfterHit(0.5f);

	WeaponInventory = CreateDefaultSubobject<UWeaponInventoryComponent>(TEXT("WeaponInventory"));
	PlayerStats = CreateDefaultSubobject<UPlayerStatsComponent>(TEXT("PlayerStats"));
	CameraFeedback = CreateDefaultSubobject<UCameraFeedbackComponent>(TEXT("CameraFeedback"));

	static ConstructorHelpers::FObjectFinder<UWeaponData> PistolAsset(TEXT("/Game/Weapons/Data/DA_Weapon_Pistol.DA_Weapon_Pistol"));
	StartingWeapon = PistolAsset.Object;

	static ConstructorHelpers::FObjectFinder<UInputAction> MoveActionAsset(TEXT("/Game/Core/Input/IA_Move.IA_Move"));
	static ConstructorHelpers::FObjectFinder<UInputAction> AimActionAsset(TEXT("/Game/Core/Input/IA_Aim.IA_Aim"));
	static ConstructorHelpers::FObjectFinder<UInputAction> FireActionAsset(TEXT("/Game/Core/Input/IA_Fire.IA_Fire"));
	static ConstructorHelpers::FObjectFinder<UInputAction> SwitchWeaponActionAsset(TEXT("/Game/Core/Input/IA_SwitchWeapon.IA_SwitchWeapon"));
	static ConstructorHelpers::FObjectFinder<UInputAction> InteractActionAsset(TEXT("/Game/Core/Input/IA_Interact.IA_Interact"));
	MoveAction = MoveActionAsset.Object;
	AimAction = AimActionAsset.Object;
	FireAction = FireActionAsset.Object;
	SwitchWeaponAction = SwitchWeaponActionAsset.Object;
	InteractAction = InteractActionAsset.Object;
	// Created by Tools/Python/setup_dynamite_input.py.
	static ConstructorHelpers::FObjectFinder<UInputAction> PlaceDynamiteActionAsset(TEXT("/Game/Core/Input/IA_PlaceDynamite.IA_PlaceDynamite"));
	PlaceDynamiteAction = PlaceDynamiteActionAsset.Object;

	// Created by Tools/Python/setup_reload_input.py.
	static ConstructorHelpers::FObjectFinder<UInputAction> ReloadActionAsset(TEXT("/Game/Core/Input/IA_Reload.IA_Reload"));
	ReloadAction = ReloadActionAsset.Object;

	DynamiteClass = ADynamite::StaticClass();

	// Created by Tools/Python/setup_diorama_style.py.
	static ConstructorHelpers::FObjectFinder<UMaterialParameterCollection> WorldInteractionAsset(TEXT("/Game/Art/Materials/MPC_WorldInteraction.MPC_WorldInteraction"));
	WorldInteractionCollection = WorldInteractionAsset.Object;
}

void AZombieEscapeCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Look chosen on the character selection screen (kept for the whole game session).
	if (const UZombieEscapeGameInstance* GameInstance = GetGameInstance<UZombieEscapeGameInstance>())
	{
		if (GameInstance->SelectedPlayerModel >= 0)
		{
			PlayerModelIndex = GameInstance->SelectedPlayerModel;
			bRandomPlayerModel = false;
		}
	}
	ApplyPlayerModel();
	Dynamite = StartingDynamite;

	HealthComponent->OnDeath.AddDynamic(this, &AZombieEscapeCharacter::HandleDeath);
	HealthComponent->OnHealthChanged.AddDynamic(this, &AZombieEscapeCharacter::HandleHealthChanged);
	ApplyCameraStyle();
	CameraFeedback->SetSpringArm(CameraBoom);

	for (TActorIterator<ADungeonGenerator> It(GetWorld()); It; ++It)
	{
		DungeonGenerator = *It;
		break;
	}
	UpdateCamera(0.f);

	UWeaponData* FirstWeapon = StartingWeapon;
	if (FirstWeapon == nullptr)
	{
		// Fallback so the game stays playable before running Tools/Python/setup_gameplay_assets.py.
		UE_LOG(LogZombieEscape, Warning, TEXT("StartingWeapon missing: using a built-in pistol."));
		FirstWeapon = NewObject<UWeaponData>(this, TEXT("BuiltInPistol"));
		FirstWeapon->DisplayName = NSLOCTEXT("Weapons", "BuiltInPistol", "Pistola");
		FirstWeapon->Damage = 12.f;
		FirstWeapon->FireRate = 4.f;
		FirstWeapon->Range = 1200.f;
		FirstWeapon->bInfiniteAmmo = true;
		StartingWeapon = FirstWeapon;
	}
	WeaponInventory->AddWeapon(FirstWeapon);
}

void AZombieEscapeCharacter::ApplyPlayerModel()
{
	TArray<const FPlayerModel*> Valid;
	for (const FPlayerModel& Model : PlayerModels)
	{
		if (Model.Mesh != nullptr)
		{
			Valid.Add(&Model);
		}
	}
	if (Valid.Num() == 0)
	{
		return;
	}

	const int32 Index = bRandomPlayerModel ? FMath::RandRange(0, Valid.Num() - 1) : FMath::Clamp(PlayerModelIndex, 0, Valid.Num() - 1);
	const FPlayerModel& Model = *Valid[Index];
	if (GetMesh()->GetSkeletalMeshAsset() != Model.Mesh)
	{
		GetMesh()->SetSkeletalMesh(Model.Mesh);
	}

	for (UStaticMeshComponent* Old : AttachmentComponents)
	{
		if (Old != nullptr)
		{
			Old->DestroyComponent();
		}
	}
	AttachmentComponents.Reset();

	for (const FPlayerAttachment& Attachment : Model.Attachments)
	{
		if (Attachment.Mesh == nullptr)
		{
			continue;
		}
		if (!GetMesh()->DoesSocketExist(Attachment.Socket))
		{
			UE_LOG(LogZombieEscape, Warning, TEXT("Player attachment %s: socket '%s' not found on %s."),
				*GetNameSafe(Attachment.Mesh), *Attachment.Socket.ToString(), *GetNameSafe(Model.Mesh));
			continue;
		}
		UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(this);
		Component->SetStaticMesh(Attachment.Mesh);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCanEverAffectNavigation(false);
		Component->SetupAttachment(GetMesh(), Attachment.Socket);
		Component->SetRelativeTransform(Attachment.Offset);
		Component->RegisterComponent();
		AttachmentComponents.Add(Component);
	}
}

void AZombieEscapeCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (EnhancedInput == nullptr)
	{
		UE_LOG(LogZombieEscape, Error, TEXT("%s requires an EnhancedInputComponent (check DefaultInput.ini)."), *GetName());
		return;
	}

	if (MoveAction)
	{
		EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AZombieEscapeCharacter::Move);
	}
	if (AimAction)
	{
		EnhancedInput->BindAction(AimAction, ETriggerEvent::Triggered, this, &AZombieEscapeCharacter::Aim);
		EnhancedInput->BindAction(AimAction, ETriggerEvent::Completed, this, &AZombieEscapeCharacter::StopAim);
		EnhancedInput->BindAction(AimAction, ETriggerEvent::Canceled, this, &AZombieEscapeCharacter::StopAim);
	}
	if (FireAction)
	{
		EnhancedInput->BindAction(FireAction, ETriggerEvent::Started, this, &AZombieEscapeCharacter::StartFire);
		EnhancedInput->BindAction(FireAction, ETriggerEvent::Completed, this, &AZombieEscapeCharacter::StopFire);
		EnhancedInput->BindAction(FireAction, ETriggerEvent::Canceled, this, &AZombieEscapeCharacter::StopFire);
	}
	if (SwitchWeaponAction)
	{
		EnhancedInput->BindAction(SwitchWeaponAction, ETriggerEvent::Started, this, &AZombieEscapeCharacter::OnSwitchWeapon);
	}
	if (InteractAction)
	{
		EnhancedInput->BindAction(InteractAction, ETriggerEvent::Started, this, &AZombieEscapeCharacter::OnInteract);
	}
	if (PlaceDynamiteAction)
	{
		EnhancedInput->BindAction(PlaceDynamiteAction, ETriggerEvent::Started, this, &AZombieEscapeCharacter::OnPlaceDynamite);
	}
	if (ReloadAction)
	{
		EnhancedInput->BindAction(ReloadAction, ETriggerEvent::Started, this, &AZombieEscapeCharacter::OnReload);
	}
}

FVector AZombieEscapeCharacter::ScreenInputToWorld(const FVector2D& Input) const
{
	// Camera yaw is fixed, so screen up/right map to the boom's forward/right on the ground plane.
	const FRotator BoomYaw(0.f, CameraBoom->GetComponentRotation().Yaw, 0.f);
	const FVector Forward = FRotationMatrix(BoomYaw).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(BoomYaw).GetUnitAxis(EAxis::Y);
	return Forward * Input.Y + Right * Input.X;
}

void AZombieEscapeCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Input = Value.Get<FVector2D>();
	// The movement component clamps the accumulated input to 1, so diagonals are not faster.
	AddMovementInput(ScreenInputToWorld(Input));
}

void AZombieEscapeCharacter::Aim(const FInputActionValue& Value)
{
	AimInput = Value.Get<FVector2D>();
}

void AZombieEscapeCharacter::StopAim(const FInputActionValue& Value)
{
	AimInput = FVector2D::ZeroVector;
}

void AZombieEscapeCharacter::StartFire(const FInputActionValue& Value)
{
	bFireHeld = true;
}

void AZombieEscapeCharacter::StopFire(const FInputActionValue& Value)
{
	bFireHeld = false;
}

void AZombieEscapeCharacter::OnSwitchWeapon(const FInputActionValue& Value)
{
	if (!IsDead())
	{
		WeaponInventory->SwitchWeapon();
	}
}

void AZombieEscapeCharacter::OnInteract(const FInputActionValue& Value)
{
	if (APickupBase* Pickup = GetInteractablePickup())
	{
		Pickup->TryPickup(this);
	}
	else if (ADungeonGenerator* Generator = DungeonGenerator.Get())
	{
		Generator->TryUnlockDoor(this);
	}
}

void AZombieEscapeCharacter::AddKeys(int32 Amount)
{
	Keys = FMath::Max(0, Keys + Amount);
}

void AZombieEscapeCharacter::OnPlaceDynamite(const FInputActionValue& Value)
{
	PlaceDynamite();
}

void AZombieEscapeCharacter::OnReload(const FInputActionValue& Value)
{
	if (IsDead())
	{
		return;
	}
	if (AWeaponBase* Weapon = WeaponInventory->GetActiveWeapon())
	{
		Weapon->StartReload();
	}
}

void AZombieEscapeCharacter::AddDynamite(int32 Amount)
{
	Dynamite = FMath::Max(0, Dynamite + Amount);
}

bool AZombieEscapeCharacter::PlaceDynamite()
{
	if (IsDead() || Dynamite <= 0 || DynamiteClass == nullptr)
	{
		return false;
	}

	// On the floor under the player. Owned by the player (kills count for it) but with no instigator, so the
	// explosion hurts the player too.
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const FRotator Yaw(0.f, GetActorRotation().Yaw, 0.f);
	if (GetWorld()->SpawnActor<ADynamite>(DynamiteClass, Feet, Yaw, SpawnParams) == nullptr)
	{
		return false;
	}
	--Dynamite;
	return true;
}

bool AZombieEscapeCharacter::UseKey()
{
	if (Keys <= 0)
	{
		return false;
	}
	--Keys;
	return true;
}

APickupBase* AZombieEscapeCharacter::GetInteractablePickup() const
{
	if (IsDead())
	{
		return nullptr;
	}

	TArray<AActor*> Overlapping;
	GetOverlappingActors(Overlapping, APickupBase::StaticClass());

	APickupBase* Nearest = nullptr;
	float NearestDistSq = TNumericLimits<float>::Max();
	for (AActor* Actor : Overlapping)
	{
		APickupBase* Pickup = Cast<APickupBase>(Actor);
		if (Pickup == nullptr || Pickup->IsAutoPickup() || Pickup->IsActorBeingDestroyed())
		{
			continue;
		}
		const float DistSq = FVector::DistSquared2D(Pickup->GetActorLocation(), GetActorLocation());
		if (DistSq < NearestDistSq)
		{
			NearestDistSq = DistSq;
			Nearest = Pickup;
		}
	}
	return Nearest;
}

void AZombieEscapeCharacter::AddCoins(int32 Amount)
{
	Coins = FMath::Max(0, Coins + Amount);
	OnCoinsChanged.Broadcast(Coins);

	if (Amount > 0)
	{
		if (AZombieEscapeGameMode* GameMode = GetWorld()->GetAuthGameMode<AZombieEscapeGameMode>())
		{
			GameMode->NotifyCoinsCollected(Amount);
		}
	}
}

FVector AZombieEscapeCharacter::GetAimDirection() const
{
	if (AimInput.SizeSquared() < AimInputThresholdSq)
	{
		return FVector::ZeroVector;
	}
	return ScreenInputToWorld(AimInput).GetSafeNormal2D();
}

bool AZombieEscapeCharacter::IsDead() const
{
	return HealthComponent != nullptr && HealthComponent->IsDead();
}

void AZombieEscapeCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateCamera(DeltaSeconds);
	UpdateCameraStyle();

	if (IsDead())
	{
		return;
	}

	UpdateFacing(DeltaSeconds);
	if (DebugTapPeriod > 0.f)
	{
		DebugTapTime += DeltaSeconds;
		bFireHeld = FMath::Fmod(DebugTapTime, DebugTapPeriod) < 0.1f;
	}
	if (!DebugMoveInput.IsZero())
	{
		DebugMoveTime += DeltaSeconds;
		const float Sign = (FMath::FloorToInt(DebugMoveTime) % 2 == 0) ? 1.f : -1.f;
		AddMovementInput(ScreenInputToWorld(DebugMoveInput * Sign));
	}
	UpdateFiring();
}

void AZombieEscapeCharacter::DebugSetCloseCamera(float Length, const FRotator& Rotation)
{
	bDebugCloseCamera = Length > 0.f;
	if (bDebugCloseCamera)
	{
		CameraBoom->TargetArmLength = Length;
		CameraBoom->SetRelativeRotation(Rotation);
		CameraBoom->TargetOffset = FVector::ZeroVector;
	}
}

void AZombieEscapeCharacter::UpdateCamera(float DeltaSeconds)
{
	if (bDebugCloseCamera)
	{
		// The camera feedback keeps adding the framing offset to TargetOffset: cancel it so the player stays centred.
		CameraBoom->SetWorldLocation(GetActorLocation() + FVector(0.f, 0.f, 40.f) - CameraBoom->TargetOffset);
		return;
	}
	const ADungeonGenerator* Generator = DungeonGenerator.Get();
	if (!bFrameCurrentRoom || Generator == nullptr)
	{
		// No dungeon (test maps): follow the character as before.
		CameraBoom->SetWorldLocation(GetActorLocation());
		return;
	}

	// Same height above the floor as when the boom was attached to the character.
	const FVector RoomCenter = Generator->GetCellWorldLocation(Generator->GetCurrentCell());
	const FVector Target(RoomCenter.X, RoomCenter.Y, GetActorLocation().Z);

	if (!bCameraPlaced)
	{
		bCameraPlaced = true;
		CameraMoveStart = CameraMoveTarget = Target;
		CameraMoveElapsed = RoomCameraMoveTime;
	}
	else if (!Target.Equals(CameraMoveTarget, 1.f))
	{
		// New room: start a quick move from wherever the camera is now.
		CameraMoveStart = CameraBoom->GetComponentLocation();
		CameraMoveTarget = Target;
		CameraMoveElapsed = 0.f;
	}

	CameraMoveElapsed += DeltaSeconds;
	const float Alpha = RoomCameraMoveTime > 0.f ? FMath::Clamp(CameraMoveElapsed / RoomCameraMoveTime, 0.f, 1.f) : 1.f;
	CameraBoom->SetWorldLocation(FMath::InterpEaseOut(CameraMoveStart, CameraMoveTarget, Alpha, 2.f));
}

void AZombieEscapeCharacter::ApplyCameraStyle()
{
	CameraBoom->SetRelativeRotation(FRotator(CameraPitch, CameraYaw, 0.f));
	CameraBoom->TargetArmLength = CameraArmLength;
	// World-space shift towards the camera along the ground, whatever the yaw.
	const FVector GroundForward = FRotator(0.f, CameraYaw, 0.f).Vector();
	CameraBoom->TargetOffset = -GroundForward * CameraFramingOffset;
	CameraBoom->bEnableCameraLag = CameraLagSpeed > 0.f;
	CameraBoom->CameraLagSpeed = CameraLagSpeed;
	TopDownCameraComponent->SetFieldOfView(CameraFieldOfView);

	FPostProcessSettings& Settings = TopDownCameraComponent->PostProcessSettings;
	Settings.bOverride_DepthOfFieldFstop = true;
	Settings.DepthOfFieldFstop = DepthOfFieldFstop;
	Settings.bOverride_DepthOfFieldSensorWidth = true;
	Settings.DepthOfFieldSensorWidth = DepthOfFieldSensorWidth;
	Settings.bOverride_DepthOfFieldFocalDistance = true;
	Settings.DepthOfFieldFocalDistance = CameraArmLength;
}

void AZombieEscapeCharacter::UpdateCameraStyle()
{
	const FVector PlayerLocation = GetActorLocation();
	TopDownCameraComponent->PostProcessSettings.DepthOfFieldFocalDistance =
		FVector::Distance(TopDownCameraComponent->GetComponentLocation(), PlayerLocation);
	if (WorldInteractionCollection != nullptr)
	{
		UKismetMaterialLibrary::SetVectorParameterValue(this, WorldInteractionCollection, TEXT("PlayerWorldPosition"), FLinearColor(PlayerLocation));
	}
}

void AZombieEscapeCharacter::UpdateFacing(float DeltaSeconds)
{
	const FVector AimDirection = GetAimDirection();
	const bool bAiming = !AimDirection.IsNearlyZero();

	// While aiming the body faces the aim direction; otherwise it faces where it walks.
	GetCharacterMovement()->bOrientRotationToMovement = !bAiming;

	if (bAiming)
	{
		const FRotator Target(0.f, AimDirection.Rotation().Yaw, 0.f);
		SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), Target, DeltaSeconds, AimTurnRate));
	}
}

bool AZombieEscapeCharacter::WantsToFire() const
{
	return bFireHeld || (bFireWhileAiming && IsAiming());
}

void AZombieEscapeCharacter::UpdateFiring()
{
	if (!WantsToFire())
	{
		return;
	}
	const FVector AimDirection = GetAimDirection();

	// The weapon owns cadence and ammo; holding fire with an empty weapon simply does nothing.
	const FVector Direction = AimDirection.IsNearlyZero() ? GetActorForwardVector() : AimDirection;
	if (WeaponInventory->FireActiveWeapon(Direction) && bCameraRecoilOnFire)
	{
		const AWeaponBase* Weapon = WeaponInventory->GetActiveWeapon();
		const UWeaponData* Data = Weapon ? Weapon->GetWeaponData() : nullptr;
		CameraFeedback->AddRecoil(Direction, Data ? Data->RecoilStrength : 1.f);
	}
}

void AZombieEscapeCharacter::HandleHealthChanged(UHealthComponent* ChangedComponent, float CurrentHealth, float MaxHealth, float Delta)
{
	if (Delta < 0.f)
	{
		if (bCameraShakeOnDamage)
		{
			CameraFeedback->AddTrauma(FMath::Clamp(-Delta / 30.f, 0.2f, 0.6f));
		}
		UGameFeedback::PlaySound2D(this, EFeedbackSound::PlayerHurt);
	}
}

void AZombieEscapeCharacter::HandleDeath(UHealthComponent* DeadComponent, AActor* Killer)
{
	AimInput = FVector2D::ZeroVector;
	bFireHeld = false;

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		DisableInput(PC);
	}

	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Provisional death feedback: ragdoll.
	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	GetMesh()->SetSimulatePhysics(true);

	if (AZombieEscapeGameMode* GameMode = GetWorld()->GetAuthGameMode<AZombieEscapeGameMode>())
	{
		GameMode->OnPlayerDied(GetController());
	}
}
