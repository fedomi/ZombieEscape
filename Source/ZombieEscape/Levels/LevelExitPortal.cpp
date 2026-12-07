// Copyright Epic Games, Inc. All Rights Reserved.

#include "Levels/LevelExitPortal.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/CombatLibrary.h"
#include "Core/GameFeedback.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Levels/DungeonGenerator.h"
#include "Materials/MaterialInterface.h"
#include "Player/ZombieEscapeCharacter.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** The actor stands this high over the floor (the generator spawns it 50 cm above the room). */
	constexpr float FloorOffset = -50.f;

	UStaticMeshComponent* MakeTrapdoorPiece(AActor* Owner, const TCHAR* Name, USceneComponent* Parent)
	{
		UStaticMeshComponent* Piece = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Piece->SetupAttachment(Parent);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		Piece->SetCastShadow(false);
		return Piece;
	}
}

ALevelExitPortal::ALevelExitPortal()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
	Trigger->InitSphereRadius(110.f);
	Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->SetCollisionObjectType(ECC_WorldDynamic);
	Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Trigger->SetGenerateOverlapEvents(true);
	Trigger->SetCanEverAffectNavigation(false);
	RootComponent = Trigger;

	// Black disc 2 m wide and 1 cm thick lying on the floor.
	Mesh = MakeTrapdoorPiece(this, TEXT("Mesh"), RootComponent);
	Mesh->SetRelativeScale3D(FVector(2.f, 2.f, 0.01f));
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, FloorOffset + 0.5f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CylinderMesh.Object);
	}

	Rim = MakeTrapdoorPiece(this, TEXT("Rim"), RootComponent);
	Rim->SetRelativeLocation(FVector(0.f, 0.f, FloorOffset));

	HingeA = CreateDefaultSubobject<USceneComponent>(TEXT("HingeA"));
	HingeA->SetupAttachment(RootComponent);
	HingeB = CreateDefaultSubobject<USceneComponent>(TEXT("HingeB"));
	HingeB->SetupAttachment(RootComponent);
	DoorA = MakeTrapdoorPiece(this, TEXT("DoorA"), HingeA);
	DoorB = MakeTrapdoorPiece(this, TEXT("DoorB"), HingeB);

	// Created by Tools/Python/setup_item_meshes.py from the Blender models.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> DoorMesh(TEXT("/Game/Art/Trapdoor/SM_TrapdoorHalf.SM_TrapdoorHalf"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> RimMesh(TEXT("/Game/Art/Trapdoor/SM_TrapdoorRim.SM_TrapdoorRim"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> LitMaterial(TEXT("/Game/Art/Materials/M_RoomFloor.M_RoomFloor"));
	DoorA->SetStaticMesh(DoorMesh.Object);
	DoorB->SetStaticMesh(DoorMesh.Object);
	Rim->SetStaticMesh(RimMesh.Object);
	TrapdoorMaterial = LitMaterial.Object;

	DoorColors = {
		FLinearColor(0.3f, 0.17f, 0.08f),
		FLinearColor(0.16f, 0.16f, 0.18f),
		FLinearColor(0.08f, 0.04f, 0.02f)
	};
}

void ALevelExitPortal::SetGenerator(ADungeonGenerator* InGenerator)
{
	Generator = InGenerator;
}

void ALevelExitPortal::BeginPlay()
{
	Super::BeginPlay();

	// Each half lies over its side of the hole and turns around a hinge on the rim; B is A turned half a circle.
	HingeA->SetRelativeLocationAndRotation(FVector(DoorRadius, 0.f, FloorOffset + DoorHeight), FRotator::ZeroRotator);
	HingeB->SetRelativeLocationAndRotation(FVector(-DoorRadius, 0.f, FloorOffset + DoorHeight), FRotator(0.f, 180.f, 0.f));
	DoorA->SetRelativeLocation(FVector(-DoorRadius, 0.f, 0.f));
	DoorB->SetRelativeLocation(FVector(-DoorRadius, 0.f, 0.f));

	UCombatLibrary::TintMesh(Mesh, HoleColor);
	for (UStaticMeshComponent* Piece : { DoorA.Get(), DoorB.Get(), Rim.Get() })
	{
		if (TrapdoorMaterial != nullptr)
		{
			for (int32 Slot = 0; Slot < Piece->GetNumMaterials(); ++Slot)
			{
				Piece->SetMaterial(Slot, TrapdoorMaterial);
			}
		}
	}
	UCombatLibrary::TintMeshSlots(DoorA, DoorColors, FLinearColor(0.3f, 0.17f, 0.08f));
	UCombatLibrary::TintMeshSlots(DoorB, DoorColors, FLinearColor(0.3f, 0.17f, 0.08f));
	UCombatLibrary::TintMesh(Rim, RimColor);

	// Without the door model the hole only shows once open.
	Mesh->SetVisibility(DoorA->GetStaticMesh() != nullptr || bOpen);
	SetDoorAngle(bOpen ? OpenAngle : 0.f);

	Trigger->OnComponentBeginOverlap.AddDynamic(this, &ALevelExitPortal::OnPortalOverlap);
}

void ALevelExitPortal::SetDoorAngle(float Angle)
{
	// Positive pitch lifts the hinge's +X: the door, which lies towards -X, swings down into the hole.
	HingeA->SetRelativeRotation(FRotator(Angle, 0.f, 0.f));
	HingeB->SetRelativeRotation(FRotator(Angle, 180.f, 0.f));
}

void ALevelExitPortal::Open()
{
	if (bOpen)
	{
		return;
	}
	bOpen = true;
	OpenStartTime = GetWorld()->GetTimeSeconds();
	ArmedTime = OpenStartTime + FMath::Max(ArmDelay, OpenTime);
	Mesh->SetVisibility(true);
	SetActorTickEnabled(true);
	UGameFeedback::PlaySound(this, EFeedbackSound::DoorOpen, GetActorLocation());

	// Re-check once armed in case the player is already standing on it.
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]() { CheckPlayerInside(); }),
		float(ArmedTime - OpenStartTime) + 0.05f, false);
}

void ALevelExitPortal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Eased in, like doors falling open under their own weight.
	const float Alpha = OpenTime > 0.f ? FMath::Clamp(float(GetWorld()->GetTimeSeconds() - OpenStartTime) / OpenTime, 0.f, 1.f) : 1.f;
	SetDoorAngle(FMath::InterpEaseIn(0.f, OpenAngle, Alpha, 2.f));
	if (Alpha >= 1.f)
	{
		SetActorTickEnabled(false);
	}
}

void ALevelExitPortal::CheckPlayerInside()
{
	TArray<AActor*> Overlapping;
	GetOverlappingActors(Overlapping, AZombieEscapeCharacter::StaticClass());
	if (Overlapping.Num() > 0)
	{
		OnPortalOverlap(Trigger, Overlapping[0], nullptr, 0, false, FHitResult());
	}
}

void ALevelExitPortal::OnPortalOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	const AZombieEscapeCharacter* Player = Cast<AZombieEscapeCharacter>(OtherActor);
	if (!bOpen || bUsed || Player == nullptr || Player->IsDead() || GetWorld()->GetTimeSeconds() < ArmedTime)
	{
		return;
	}

	if (ADungeonGenerator* Gen = Generator.Get())
	{
		bUsed = true;
		Gen->AdvanceToNextLevel();
	}
}
