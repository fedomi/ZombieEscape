// Copyright Epic Games, Inc. All Rights Reserved.

#include "ZombieEscapeCharacter.h"
#include "ZombieEscapeProjectile.h"
#include "UObject/ConstructorHelpers.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/DecalComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/InputComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Materials/Material.h"
#include "Engine/World.h"

AZombieEscapeCharacter::AZombieEscapeCharacter()
	: RangeStat(1200.f)
	, ShootDelay(0.25f)
{
	// Set size for player capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);

	// Don't rotate character to camera direction
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true; // Rotate character to moving direction
	GetCharacterMovement()->RotationRate = FRotator(0.f, 640.f, 0.f);
	GetCharacterMovement()->bConstrainToPlane = true;
	GetCharacterMovement()->bSnapToPlaneAtStart = true;

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> PlayerMesh(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny.SKM_Manny"));
	if (PlayerMesh.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(PlayerMesh.Object);
		GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -97.f));
		GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	}

	static ConstructorHelpers::FClassFinder<UAnimInstance> PlayerAnimBlueprint(TEXT("/Game/Characters/Mannequins/Animations/ABP_Manny"));
	if (PlayerAnimBlueprint.Succeeded())
	{
		GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		GetMesh()->SetAnimInstanceClass(PlayerAnimBlueprint.Class);
	}

	// Create a camera boom...
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->SetUsingAbsoluteRotation(true); // Don't want arm to rotate when character does
	CameraBoom->TargetArmLength = 800.f;
	CameraBoom->SetRelativeRotation(FRotator(-60.f, 0.f, 0.f));
	CameraBoom->bDoCollisionTest = false; // Don't want to pull camera in when it collides with level

	// Create a camera...
	TopDownCameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("TopDownCamera"));
	TopDownCameraComponent->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	TopDownCameraComponent->bUsePawnControlRotation = false; // Camera does not rotate relative to arm

	// Activate ticking in order to update the cursor every frame.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	ProjectileClass = AZombieEscapeProjectile::StaticClass();
}

void AZombieEscapeCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
}

void AZombieEscapeCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &AZombieEscapeCharacter::MoveForward);
	PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &AZombieEscapeCharacter::MoveRight);

	PlayerInputComponent->BindKey(EKeys::Up, IE_Pressed, this, &AZombieEscapeCharacter::FireUp);
	PlayerInputComponent->BindKey(EKeys::Down, IE_Pressed, this, &AZombieEscapeCharacter::FireDown);
	PlayerInputComponent->BindKey(EKeys::Left, IE_Pressed, this, &AZombieEscapeCharacter::FireLeft);
	PlayerInputComponent->BindKey(EKeys::Right, IE_Pressed, this, &AZombieEscapeCharacter::FireRight);
}

void AZombieEscapeCharacter::MoveForward(float Value)
{
	if (Controller != nullptr && Value != 0.0f)
	{
		const FRotator Rotation = Controller->GetControlRotation();
		const FRotator YawRotation(0.f, Rotation.Yaw, 0.f);
		const FVector Direction = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		AddMovementInput(Direction, Value);
	}
}

void AZombieEscapeCharacter::MoveRight(float Value)
{
	if (Controller != nullptr && Value != 0.0f)
	{
		const FRotator Rotation = Controller->GetControlRotation();
		const FRotator YawRotation(0.f, Rotation.Yaw, 0.f);
		const FVector Direction = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
		AddMovementInput(Direction, Value);
	}
}

void AZombieEscapeCharacter::FireBullet(const FVector& Direction)
{
	if (ProjectileClass == nullptr || Direction.IsNearlyZero())
	{
		return;
	}

	const FVector SpawnLocation = GetActorLocation() + Direction.GetSafeNormal() * 60.f + FVector(0.f, 0.f, 20.f);
	const FRotator SpawnRotation = Direction.Rotation();

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.Instigator = this;

	if (AZombieEscapeProjectile* Projectile = GetWorld()->SpawnActor<AZombieEscapeProjectile>(ProjectileClass, SpawnLocation, SpawnRotation, SpawnParams))
	{
		Projectile->SetRange(RangeStat);
		Projectile->SetDirection(Direction);
	}
}

void AZombieEscapeCharacter::FireUp()
{
	FireBullet(FVector::ForwardVector);
}

void AZombieEscapeCharacter::FireDown()
{
	FireBullet(-FVector::ForwardVector);
}

void AZombieEscapeCharacter::FireLeft()
{
	FireBullet(-FVector::RightVector);
}

void AZombieEscapeCharacter::FireRight()
{
	FireBullet(FVector::RightVector);
}
