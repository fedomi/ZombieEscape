// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/CharacterPreviewActor.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Player/ZombieEscapeCharacter.h"
#include "UObject/ConstructorHelpers.h"

ACharacterPreviewActor::ACharacterPreviewActor()
{
	PrimaryActorTick.bCanEverTick = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Turntable = CreateDefaultSubobject<USceneComponent>(TEXT("Turntable"));
	Turntable->SetupAttachment(RootComponent);

	// Feet on the root; the mesh faces its +Y, so -90 yaw turns it to the actor's +X, where the camera is.
	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Turntable);
	Body->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Full body framed from the front, a little above the centre of the screen (the picker sits below).
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->SetRelativeLocationAndRotation(FVector(850.f, 0.f, 100.f), FRotator(-1.2f, 180.f, 0.f));
	Camera->SetFieldOfView(38.f);
	// Fixed exposure, as in the dungeon (EV100 0), so the lights below read the same every time.
	Camera->PostProcessSettings.bOverride_AutoExposureMinBrightness = true;
	Camera->PostProcessSettings.AutoExposureMinBrightness = 0.f;
	Camera->PostProcessSettings.bOverride_AutoExposureMaxBrightness = true;
	Camera->PostProcessSettings.AutoExposureMaxBrightness = 0.f;
	Camera->PostProcessSettings.bOverride_VignetteIntensity = true;
	Camera->PostProcessSettings.VignetteIntensity = 0.6f;

	// Spot rather than directional: the menu map has its own sun, and two directional lights compete.
	KeyLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("KeyLight"));
	KeyLight->SetupAttachment(RootComponent);
	KeyLight->SetRelativeLocationAndRotation(FVector(400.f, 250.f, 450.f), FRotator(-40.f, -150.f, 0.f));
	KeyLight->SetIntensity(40000.f);
	KeyLight->SetAttenuationRadius(2000.f);
	KeyLight->SetOuterConeAngle(40.f);
	KeyLight->SetLightColor(FLinearColor(1.f, 0.88f, 0.75f));
	KeyLight->SetCastShadows(false);

	FillLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FillLight"));
	FillLight->SetupAttachment(RootComponent);
	FillLight->SetRelativeLocation(FVector(250.f, -200.f, 160.f));
	FillLight->SetIntensity(6000.f);
	FillLight->SetAttenuationRadius(1200.f);
	FillLight->SetLightColor(FLinearColor(0.55f, 0.6f, 1.f));
	FillLight->SetCastShadows(false);

	// Red rim from behind, the game's accent colour.
	RimLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("RimLight"));
	RimLight->SetupAttachment(RootComponent);
	RimLight->SetRelativeLocation(FVector(-180.f, 120.f, 220.f));
	RimLight->SetIntensity(9000.f);
	RimLight->SetAttenuationRadius(1000.f);
	RimLight->SetLightColor(FLinearColor(1.f, 0.25f, 0.15f));
	RimLight->SetCastShadows(false);

	static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(TEXT("/Game/PolygonCityZombies/EpicContent/Mannequin/Animations/ThirdPersonIdle.ThirdPersonIdle"));
	IdleAnimation = Idle.Object;
}

void ACharacterPreviewActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	Turntable->SetRelativeRotation(FRotator(0.f, SwayAngle * FMath::Sin(Time * UE_TWO_PI / SwayPeriod), 0.f));
}

void ACharacterPreviewActor::ShowModel(const FPlayerModel& Model)
{
	for (UStaticMeshComponent* Old : Attachments)
	{
		if (Old != nullptr)
		{
			Old->DestroyComponent();
		}
	}
	Attachments.Reset();

	Body->SetSkeletalMesh(Model.Mesh);
	if (IdleAnimation != nullptr)
	{
		Body->PlayAnimation(IdleAnimation, true);
	}
	for (const FPlayerAttachment& Attachment : Model.Attachments)
	{
		if (Attachment.Mesh == nullptr || !Body->DoesSocketExist(Attachment.Socket))
		{
			continue;
		}
		UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(this);
		Component->SetStaticMesh(Attachment.Mesh);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetupAttachment(Body, Attachment.Socket);
		Component->SetRelativeTransform(Attachment.Offset);
		Component->RegisterComponent();
		Attachments.Add(Component);
	}
}
