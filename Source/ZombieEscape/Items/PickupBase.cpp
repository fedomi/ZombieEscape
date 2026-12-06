// Copyright Epic Games, Inc. All Rights Reserved.

#include "Items/PickupBase.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/CombatLibrary.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Player/PlayerStatsComponent.h"
#include "Player/ZombieEscapeCharacter.h"
#include "UObject/ConstructorHelpers.h"

APickupBase::APickupBase()
{
	PrimaryActorTick.bCanEverTick = true;

	PickupSphere = CreateDefaultSubobject<USphereComponent>(TEXT("PickupSphere"));
	PickupSphere->InitSphereRadius(70.f);
	PickupSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	PickupSphere->SetCollisionObjectType(ECC_WorldDynamic);
	PickupSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	PickupSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	PickupSphere->SetGenerateOverlapEvents(true);
	PickupSphere->SetCanEverAffectNavigation(false);
	RootComponent = PickupSphere;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetRelativeScale3D(FVector(0.3f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}
}

void APickupBase::BeginPlay()
{
	Super::BeginPlay();

	SpawnTime = GetWorld()->GetTimeSeconds();
	BaseMeshLocation = Mesh->GetRelativeLocation();
	PickupSphere->OnComponentBeginOverlap.AddDynamic(this, &APickupBase::OnPickupOverlap);
}

void APickupBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const double Now = GetWorld()->GetTimeSeconds();
	// Around the vertical axis, whatever the mesh's own tilt (a tilted coin flips instead of rolling in place).
	Mesh->AddRelativeRotation(FRotator(0.f, SpinSpeed * DeltaSeconds, 0.f));
	Mesh->SetRelativeLocation(BaseMeshLocation + FVector(0.f, 0.f, FMath::Sin(Now * 3.0) * BobHeight));

	UpdateMagnet(DeltaSeconds);

	// Auto pickups that were refused (ammo full) or touched during the spawn delay retry while overlapped.
	if (bAutoPickup && Now - SpawnTime >= PickupDelay)
	{
		TArray<AActor*> Overlapping;
		GetOverlappingActors(Overlapping, AZombieEscapeCharacter::StaticClass());
		for (AActor* Actor : Overlapping)
		{
			if (TryPickup(Cast<AZombieEscapeCharacter>(Actor)))
			{
				return;
			}
		}
	}
}

void APickupBase::UpdateMagnet(float DeltaSeconds)
{
	if (!bMagnetic || Price > 0 || GetWorld()->GetTimeSeconds() - SpawnTime < PickupDelay)
	{
		return;
	}
	AZombieEscapeCharacter* Player = Cast<AZombieEscapeCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	const UPlayerStatsComponent* Stats = Player ? Player->FindComponentByClass<UPlayerStatsComponent>() : nullptr;
	if (Stats == nullptr || Player->IsDead())
	{
		return;
	}
	const float Radius = Stats->GetStat(EPlayerStat::MagnetRadius);
	if (Radius <= 0.f || !CanBeAttractedBy(Player))
	{
		return;
	}

	// Only horizontal movement: the pickup keeps its height above the floor.
	const FVector ToPlayer = (Player->GetActorLocation() - GetActorLocation()) * FVector(1.f, 1.f, 0.f);
	const float Distance = ToPlayer.Size();
	if (Distance > Radius || Distance < KINDA_SMALL_NUMBER)
	{
		return;
	}
	const float Step = FMath::Min(Distance, MagnetSpeed * DeltaSeconds);
	SetActorLocation(GetActorLocation() + ToPlayer / Distance * Step);
}

void APickupBase::OnPickupOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (bAutoPickup && GetWorld()->GetTimeSeconds() - SpawnTime >= PickupDelay)
	{
		TryPickup(Cast<AZombieEscapeCharacter>(OtherActor));
	}
}

bool APickupBase::TryPickup(AZombieEscapeCharacter* Character)
{
	if (Character == nullptr || Character->IsDead() || IsActorBeingDestroyed())
	{
		return false;
	}
	if (Price > 0 && Character->GetCoins() < Price)
	{
		UGameFeedback::PlaySound2D(this, EFeedbackSound::Denied);
		return false;
	}
	if (!ApplyPickup(Character))
	{
		return false;
	}
	if (Price > 0)
	{
		Character->AddCoins(-Price);
		UGameFeedback::PlaySound2D(this, EFeedbackSound::Purchase);
	}
	else
	{
		UGameFeedback::PlaySound(this, GetPickupSound(), GetActorLocation());
	}
	UGameFeedback::SpawnEffect(this, EFeedbackEffect::Pickup, GetActorLocation());
	Destroy();
	return true;
}

void APickupBase::SetShopPrice(int32 InPrice)
{
	Price = FMath::Max(0, InPrice);
	if (Price > 0)
	{
		bAutoPickup = false;
	}
}

FText APickupBase::GetPromptText() const
{
	return NSLOCTEXT("Pickup", "DefaultPrompt", "Objeto");
}

FText APickupBase::GetFullPromptText() const
{
	if (Price > 0)
	{
		return FText::Format(NSLOCTEXT("Pickup", "BuyPrompt", "Comprar {0} ({1} monedas)"), GetPromptText(), FText::AsNumber(Price));
	}
	return FText::Format(NSLOCTEXT("Pickup", "TakePrompt", "Recoger {0}"), GetPromptText());
}

void APickupBase::SetMeshColor(const FLinearColor& Color)
{
	UCombatLibrary::TintMesh(Mesh, Color);
}
