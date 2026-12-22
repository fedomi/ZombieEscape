// Copyright Epic Games, Inc. All Rights Reserved.

#include "Player/ZombieEscapePlayerController.h"

#include "UnrealClient.h"
#include "Player/PlayerAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Weapons/WeaponBase.h"
#include "Weapons/WeaponInventoryComponent.h"
#include "Weapons/WeaponData.h"
#include "Player/ZombieEscapeCharacter.h"
#include "GameFramework/Character.h"
#include "Weapons/StatusEffectComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextureRenderTarget2D.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryWriter.h"

#include "Core/ZombieEscapeGameMode.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Levels/DungeonGenerator.h"
#include "TimerManager.h"
#include "Blueprint/UserWidget.h"
#include "UI/ZombieEscapeHUD.h"
#include "UObject/ConstructorHelpers.h"
#include "ZombieEscape.h"

AZombieEscapePlayerController::AZombieEscapePlayerController()
{
	bShowMouseCursor = false;

	static ConstructorHelpers::FObjectFinder<UInputMappingContext> MappingContextAsset(TEXT("/Game/Core/Input/IMC_Default.IMC_Default"));
	static ConstructorHelpers::FObjectFinder<UInputAction> RestartActionAsset(TEXT("/Game/Core/Input/IA_Restart.IA_Restart"));
	static ConstructorHelpers::FObjectFinder<UInputAction> PauseActionAsset(TEXT("/Game/Core/Input/IA_Pause.IA_Pause"));
	DefaultMappingContext = MappingContextAsset.Object;
	RestartAction = RestartActionAsset.Object;
	PauseAction = PauseActionAsset.Object;
}

void AZombieEscapePlayerController::BeginPlay()
{
	Super::BeginPlay();

	SetInputMode(FInputModeGameOnly());

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (DefaultMappingContext)
		{
			Subsystem->AddMappingContext(DefaultMappingContext, 0);
		}
		else
		{
			UE_LOG(LogZombieEscape, Error, TEXT("DefaultMappingContext missing: run Tools/Python/setup_project_assets.py."));
		}
	}
}

void AZombieEscapePlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent))
	{
		if (RestartAction)
		{
			EnhancedInput->BindAction(RestartAction, ETriggerEvent::Started, this, &AZombieEscapePlayerController::OnRestartPressed);
		}
		if (PauseAction)
		{
			// IA_Pause has bTriggerWhenPaused, so the same key also closes the menu.
			EnhancedInput->BindAction(PauseAction, ETriggerEvent::Started, this, &AZombieEscapePlayerController::OnPausePressed);
		}
	}
	else
	{
		UE_LOG(LogZombieEscape, Error, TEXT("'%s' needs an EnhancedInputComponent (check DefaultInput.ini)."), *GetNameSafe(this));
	}
}

AZombieEscapeHUD* AZombieEscapePlayerController::GetGameHUD() const
{
	return Cast<AZombieEscapeHUD>(GetHUD());
}

void AZombieEscapePlayerController::ApplyMenuInputMode(UUserWidget* FocusWidget)
{
	if (FocusWidget != nullptr)
	{
		// The menu focuses its first button itself (the user widget root is not focusable).
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
		bShowMouseCursor = true;
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
		bShowMouseCursor = false;
	}
}

void AZombieEscapePlayerController::OnPausePressed()
{
	if (bWaitingForRestart)
	{
		return;
	}
	SetGamePausedWithMenu(!IsPaused());
}

void AZombieEscapePlayerController::SetGamePausedWithMenu(bool bPaused)
{
	if (bWaitingForRestart && bPaused)
	{
		return;
	}
	SetPause(bPaused);

	AZombieEscapeHUD* GameHUD = GetGameHUD();
	UUserWidget* Menu = GameHUD ? GameHUD->ShowPauseMenu(bPaused) : nullptr;
	ApplyMenuInputMode(bPaused ? Menu : nullptr);
}

void AZombieEscapePlayerController::NotifyPlayerDied()
{
	bWaitingForRestart = true;
	DeathTime = GetWorld()->GetTimeSeconds();
	ScheduleEndScreen();
}

void AZombieEscapePlayerController::NotifyRunWon()
{
	bRunWon = true;
	bWaitingForRestart = true;
	DeathTime = GetWorld()->GetTimeSeconds();
	if (APawn* ControlledPawn = GetPawn())
	{
		ControlledPawn->DisableInput(this);
	}
	ScheduleEndScreen();
}

void AZombieEscapePlayerController::ScheduleEndScreen()
{
	if (IsPaused())
	{
		SetGamePausedWithMenu(false);
	}
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		const AZombieEscapeGameMode* GameMode = GetWorld()->GetAuthGameMode<AZombieEscapeGameMode>();
		FRunSummary Summary = GameMode ? GameMode->GetRunSummary() : FRunSummary();
		Summary.bWon = bRunWon;
		if (AZombieEscapeHUD* GameHUD = GetGameHUD())
		{
			ApplyMenuInputMode(GameHUD->ShowEndScreen(Summary));
		}
	}), FMath::Max(0.1f, RestartInputDelay), false);
}

void AZombieEscapePlayerController::ScreenshotIn(float Delay)
{
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, []()
	{
		FScreenshotRequest::RequestScreenshot(true);
		UE_LOG(LogZombieEscape, Log, TEXT("ScreenshotIn: screenshot requested."));
	}), FMath::Max(0.01f, Delay), false);
}

namespace
{
	/** HUD icon name -> mesh of the POLYGON Icons pack (/Game/PolygonIcons/Meshes/SM_Icon_<Mesh>). */
	const TPair<const TCHAR*, const TCHAR*> BakeHudIconsList[] = {
		{ TEXT("Health"), TEXT("Heart_01") },
		{ TEXT("Coin"), TEXT("Coin_01") },
		{ TEXT("Key"), TEXT("Key_01") },
		{ TEXT("Dynamite"), TEXT("Dynamite_01") },
		{ TEXT("Ammo"), TEXT("Ammo_01") },
		{ TEXT("Weapon"), TEXT("Gun_01") },
		{ TEXT("Boss"), TEXT("Skull_01") },
		{ TEXT("Level"), TEXT("Tomb_Stone_03") },
		{ TEXT("Item"), TEXT("Star_01") },
		{ TEXT("Reload"), TEXT("Refresh_01") },
		{ TEXT("Male"), TEXT("Gender_Male_01") },
		{ TEXT("Female"), TEXT("Gender_Female_01") },
	};
	constexpr int32 IconBakeSize = 512;
	// High above the rooms (below the ground the atmosphere hides the sun).
	const FVector IconBakeOrigin(0.f, 0.f, 20000.f);
}

void AZombieEscapePlayerController::BakeHudIcons()
{
#if !UE_BUILD_SHIPPING
	IconBakeTarget = NewObject<UTextureRenderTarget2D>(this);
	IconBakeTarget->ClearColor = FLinearColor(0.f, 0.f, 0.f, 0.f);
	IconBakeTarget->InitCustomFormat(IconBakeSize, IconBakeSize, PF_FloatRGBA, true);

	IconBakeCapture = GetWorld()->SpawnActor<ASceneCapture2D>(IconBakeOrigin - FVector(0.f, 1000.f, 0.f), FRotator(0.f, 90.f, 0.f));
	USceneCaptureComponent2D* Capture = IconBakeCapture->GetCaptureComponent2D();
	Capture->ProjectionType = ECameraProjectionMode::Orthographic;
	Capture->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
	Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	Capture->TextureTarget = IconBakeTarget;
	Capture->bCaptureEveryFrame = false;
	Capture->bCaptureOnMovement = false;
	// Only the mesh, in its own colours (unlit: the map's sun comes from above and darkens the icon faces).
	Capture->ShowFlags.SetLighting(false);
	Capture->ShowFlags.SetAtmosphere(false);
	Capture->ShowFlags.SetFog(false);
	Capture->ShowFlags.SetCloud(false);

	IconBakeIndex = 0;
	// The first second lets the icon materials compile.
	GetWorldTimerManager().SetTimer(IconBakeTimer, this, &AZombieEscapePlayerController::BakeNextHudIcon, 0.5f, true, 2.f);
	UE_LOG(LogZombieEscape, Log, TEXT("BakeHudIcons: %d icons."), int32(UE_ARRAY_COUNT(BakeHudIconsList)));
#endif
}

void AZombieEscapePlayerController::BakeNextHudIcon()
{
#if !UE_BUILD_SHIPPING
	if (IconBakeCapture == nullptr)
	{
		return;
	}
	if (IconBakePending == nullptr)
	{
		// Odd ticks: spawn the next icon (or finish).
		if (IconBakeIndex >= int32(UE_ARRAY_COUNT(BakeHudIconsList)))
		{
			GetWorldTimerManager().ClearTimer(IconBakeTimer);
			IconBakeCapture->Destroy();
			IconBakeCapture = nullptr;
			UE_LOG(LogZombieEscape, Log, TEXT("BakeHudIcons: done."));
			return;
		}
		const TPair<const TCHAR*, const TCHAR*>& Next = BakeHudIconsList[IconBakeIndex];
		const FString NextPath = FString::Printf(TEXT("/Game/PolygonIcons/Meshes/SM_Icon_%s.SM_Icon_%s"), Next.Value, Next.Value);
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *NextPath);
		if (Mesh == nullptr)
		{
			UE_LOG(LogZombieEscape, Warning, TEXT("BakeHudIcons: missing %s"), *NextPath);
			++IconBakeIndex;
			return;
		}
		IconBakePending = GetWorld()->SpawnActor<AStaticMeshActor>(IconBakeOrigin, FRotator::ZeroRotator);
		IconBakePending->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		IconBakePending->GetStaticMeshComponent()->SetStaticMesh(Mesh);
		return;
	}

	// Even ticks: capture the icon spawned on the previous tick.
	const TPair<const TCHAR*, const TCHAR*>& Entry = BakeHudIconsList[IconBakeIndex++];
	const FString MeshPath = Entry.Value;
	AStaticMeshActor* Icon = IconBakePending;
	IconBakePending = nullptr;
	const FBox Bounds = Icon->GetComponentsBoundingBox();
	const FVector Center = Bounds.GetCenter();
	const FVector Extent = Bounds.GetExtent();

	// The pack's icons are flat along Y and face -Y: look at them from -Y.
	USceneCaptureComponent2D* Capture = IconBakeCapture->GetCaptureComponent2D();
	IconBakeCapture->SetActorLocationAndRotation(Center - FVector(0.f, 1000.f, 0.f), FRotator(0.f, 90.f, 0.f));
	Capture->OrthoWidth = FMath::Max(Extent.X, Extent.Z) * 2.f * 1.1f;
	Capture->ShowOnlyActors = { Icon };
	// Colour, then depth for the mask (the scene colour alpha is not usable). Captured twice: the first one can
	// still miss streamed-in textures.
	auto CaptureFloats = [this, Capture](ESceneCaptureSource Source, TArray<FFloat16Color>& Out)
	{
		Capture->CaptureSource = Source;
		Capture->CaptureScene();
		Capture->CaptureScene();
		if (FTextureRenderTargetResource* Resource = IconBakeTarget->GameThread_GetRenderTargetResource())
		{
			Resource->ReadFloat16Pixels(Out);
		}
	};
	TArray<FFloat16Color> Pixels;
	TArray<FFloat16Color> Depth;
	CaptureFloats(ESceneCaptureSource::SCS_SceneColorHDR, Pixels);
	CaptureFloats(ESceneCaptureSource::SCS_SceneDepth, Depth);
	Icon->Destroy();
	if (Pixels.Num() != IconBakeSize * IconBakeSize || Depth.Num() != Pixels.Num())
	{
		UE_LOG(LogZombieEscape, Warning, TEXT("BakeHudIcons: could not read %s"), Entry.Key);
		return;
	}

	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes);
	uint32 Width = IconBakeSize, Height = IconBakeSize;
	Writer << Width << Height;
	for (int32 Index = 0; Index < Pixels.Num(); ++Index)
	{
		const FFloat16Color& Pixel = Pixels[Index];
		// Opaque where something is closer than the far background (the capture is 1000 cm away).
		float R = Pixel.R.GetFloat(), G = Pixel.G.GetFloat(), B = Pixel.B.GetFloat();
		float A = Depth[Index].R.GetFloat() < 5000.f ? 1.f : 0.f;
		Writer << R << G << B << A;
	}
	const FString OutPath = FPaths::ProjectDir() / TEXT("SourceArt/UI/Icons") / (FString(Entry.Key) + TEXT(".rgba"));
	FFileHelper::SaveArrayToFile(Bytes, *OutPath);
	UE_LOG(LogZombieEscape, Log, TEXT("BakeHudIcons: %s <- %s"), *OutPath, *MeshPath);
#endif
}

void AZombieEscapePlayerController::DebugStatus(const FString& Effect)
{
	FStatusEffectSpec Spec;
	Spec.EffectClass = Effect.Equals(TEXT("Burn"), ESearchCase::IgnoreCase)
		? TSubclassOf<UStatusEffectComponent>(UBurnStatusEffect::StaticClass())
		: TSubclassOf<UStatusEffectComponent>(UPoisonStatusEffect::StaticClass());
	Spec.Duration = 30.f;
	Spec.Magnitude = 0.f;
	TArray<AActor*> Targets;
	UGameplayStatics::GetAllActorsOfClass(this, ACharacter::StaticClass(), Targets);
	for (AActor* Target : Targets)
	{
		UStatusEffectComponent::ApplyStatusEffect(Target, Spec, nullptr, nullptr, FVector::ZeroVector);
	}
}

void AZombieEscapePlayerController::DebugLogArm(float Interval)
{
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		const AZombieEscapeCharacter* PlayerCharacter = Cast<AZombieEscapeCharacter>(GetPawn());
		const USkeletalMeshComponent* Mesh = PlayerCharacter ? PlayerCharacter->GetMesh() : nullptr;
		const UPlayerAnimInstance* Anim = Mesh ? Cast<UPlayerAnimInstance>(Mesh->GetAnimInstance()) : nullptr;
		if (Anim == nullptr)
		{
			return;
		}
		const FTransform C = Mesh->GetComponentTransform();
		auto Local = [&](const TCHAR* Bone) { return C.InverseTransformPosition(Mesh->GetBoneLocation(Bone)).ToString(); };
		UE_LOG(LogZombieEscape, Warning, TEXT("[ARM] weight %.2f fire %d yaw %.1f lod %d | upperarm %s | lowerarm %s | hand %s"), Anim->GetArmRaiseWeight(),
			PlayerCharacter->WantsToFire() ? 1 : 0, PlayerCharacter->GetActorRotation().Yaw, Mesh->GetPredictedLODLevel(),
			*Local(TEXT("upperarm_r")), *Local(TEXT("lowerarm_r")), *Local(TEXT("hand_r")));
	}), FMath::Max(0.05f, Interval), true);
}

void AZombieEscapePlayerController::DebugTapFire(float Period)
{
	if (AZombieEscapeCharacter* PlayerCharacter = Cast<AZombieEscapeCharacter>(GetPawn()))
	{
		PlayerCharacter->DebugSetTapFire(Period);
	}
}

void AZombieEscapePlayerController::DebugMove(float X, float Y)
{
	if (AZombieEscapeCharacter* PlayerCharacter = Cast<AZombieEscapeCharacter>(GetPawn()))
	{
		PlayerCharacter->DebugSetMoveInput(FVector2D(X, Y));
	}
}

void AZombieEscapePlayerController::DebugAim(float X, float Y)
{
	if (AZombieEscapeCharacter* PlayerCharacter = Cast<AZombieEscapeCharacter>(GetPawn()))
	{
		PlayerCharacter->DebugSetAimInput(FVector2D(X, Y));
	}
}

void AZombieEscapePlayerController::DebugOffset(float X, float Y)
{
	if (APawn* PlayerPawn = GetPawn())
	{
		PlayerPawn->SetActorLocation(PlayerPawn->GetActorLocation() + FVector(X, Y, 0.f));
	}
}

void AZombieEscapePlayerController::DebugGiveWeapon(const FString& Name)
{
	AZombieEscapeCharacter* PlayerCharacter = Cast<AZombieEscapeCharacter>(GetPawn());
	const FString Path = FString::Printf(TEXT("/Game/Weapons/Data/DA_Weapon_%s.DA_Weapon_%s"), *Name, *Name);
	if (UWeaponData* Data = LoadObject<UWeaponData>(nullptr, *Path); PlayerCharacter != nullptr && Data != nullptr)
	{
		PlayerCharacter->GetWeaponInventory()->AddWeapon(Data);
	}
}

void AZombieEscapePlayerController::DebugLogWeapon(float Delay)
{
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		const AZombieEscapeCharacter* PlayerCharacter = Cast<AZombieEscapeCharacter>(GetPawn());
		const AWeaponBase* Weapon = PlayerCharacter ? PlayerCharacter->GetWeaponInventory()->GetActiveWeapon() : nullptr;
		if (Weapon == nullptr)
		{
			return;
		}
		const FTransform T = Weapon->GetActorTransform();
		const FVector Facing = PlayerCharacter->GetActorForwardVector();
		auto Angle = [&Facing](const FVector& Axis) { return FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(Axis.GetSafeNormal(), Facing))); };
		UE_LOG(LogZombieEscape, Warning, TEXT("[WPN] relative rot %s loc %s"), *Weapon->GetRootComponent()->GetRelativeRotation().ToString(),
			*Weapon->GetRootComponent()->GetRelativeLocation().ToString());
		UE_LOG(LogZombieEscape, Warning, TEXT("[WPN] facing %s | X %s (%.1f deg) | Y %s (%.1f deg) | Z %s (%.1f deg)"), *Facing.ToString(),
			*T.GetUnitAxis(EAxis::X).ToString(), Angle(T.GetUnitAxis(EAxis::X)),
			*T.GetUnitAxis(EAxis::Y).ToString(), Angle(T.GetUnitAxis(EAxis::Y)),
			*T.GetUnitAxis(EAxis::Z).ToString(), Angle(T.GetUnitAxis(EAxis::Z)));
	}), FMath::Max(0.01f, Delay), false);
}

void AZombieEscapePlayerController::DebugCloseCamera(float Length, float Pitch, float Yaw)
{
	if (AZombieEscapeCharacter* PlayerCharacter = Cast<AZombieEscapeCharacter>(GetPawn()))
	{
		PlayerCharacter->DebugSetCloseCamera(Length, FRotator(Pitch, Yaw, 0.f));
	}
}

void AZombieEscapePlayerController::DebugWeaponOffset(float Pitch, float Yaw, float Roll, float X, float Y, float Z)
{
	const AZombieEscapeCharacter* PlayerCharacter = Cast<AZombieEscapeCharacter>(GetPawn());
	if (AWeaponBase* Weapon = PlayerCharacter ? PlayerCharacter->GetWeaponInventory()->GetActiveWeapon() : nullptr)
	{
		Weapon->SetActorRelativeLocation(FVector(X, Y, Z));
		Weapon->SetActorRelativeRotation(FRotator(Pitch, Yaw, Roll));
		UE_LOG(LogZombieEscape, Warning, TEXT("[WPN] offset %s %s"), *FRotator(Pitch, Yaw, Roll).ToString(), *FVector(X, Y, Z).ToString());
	}
}

void AZombieEscapePlayerController::DebugGrip(float AxisX, float AxisY, float AxisZ, float Angle1, float Angle2, float Angle3)
{
	const AZombieEscapeCharacter* PlayerCharacter = Cast<AZombieEscapeCharacter>(GetPawn());
	if (UPlayerAnimInstance* Anim = PlayerCharacter ? Cast<UPlayerAnimInstance>(PlayerCharacter->GetMesh()->GetAnimInstance()) : nullptr)
	{
		Anim->GripCurlAxis = FVector(AxisX, AxisY, AxisZ);
		Anim->GripFingerAngles = { Angle1, Angle2, Angle3, Angle1, Angle2, Angle3 };
	}
}

void AZombieEscapePlayerController::DungeonSeed(int32 Seed)
{
	for (TActorIterator<ADungeonGenerator> It(GetWorld()); It; ++It)
	{
		It->RestartWithSeed(Seed);
		return;
	}
	UE_LOG(LogZombieEscape, Warning, TEXT("DungeonSeed: no DungeonGenerator in this map."));
}

void AZombieEscapePlayerController::DungeonStartLevel(int32 Level)
{
	for (TActorIterator<ADungeonGenerator> It(GetWorld()); It; ++It)
	{
		It->StartLevel(Level);
		return;
	}
}

void AZombieEscapePlayerController::DungeonNextLevel()
{
	for (TActorIterator<ADungeonGenerator> It(GetWorld()); It; ++It)
	{
		It->AdvanceToNextLevel();
		return;
	}
	UE_LOG(LogZombieEscape, Warning, TEXT("DungeonNextLevel: no DungeonGenerator in this map."));
}

void AZombieEscapePlayerController::DungeonGotoRoom(const FString& RoomType)
{
	const int64 Value = StaticEnum<EDungeonRoomType>()->GetValueByNameString(RoomType);
	if (Value == INDEX_NONE)
	{
		UE_LOG(LogZombieEscape, Warning, TEXT("DungeonGotoRoom: unknown room type '%s'."), *RoomType);
		return;
	}
	for (TActorIterator<ADungeonGenerator> It(GetWorld()); It; ++It)
	{
		if (!It->TeleportPlayerToRoom(EDungeonRoomType(Value)))
		{
			UE_LOG(LogZombieEscape, Warning, TEXT("DungeonGotoRoom: no '%s' room in this level."), *RoomType);
		}
		return;
	}
}

bool AZombieEscapePlayerController::CanRestart() const
{
	return bWaitingForRestart && GetWorld()->GetTimeSeconds() - DeathTime >= RestartInputDelay;
}

void AZombieEscapePlayerController::OnRestartPressed()
{
	if (!CanRestart())
	{
		return;
	}

	if (AZombieEscapeGameMode* GameMode = GetWorld()->GetAuthGameMode<AZombieEscapeGameMode>())
	{
		GameMode->RestartRun();
	}
}
