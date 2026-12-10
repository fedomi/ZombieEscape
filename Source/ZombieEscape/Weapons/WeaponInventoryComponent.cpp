// Copyright Epic Games, Inc. All Rights Reserved.

#include "Weapons/WeaponInventoryComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Weapons/WeaponBase.h"
#include "Weapons/WeaponData.h"

UWeaponInventoryComponent::UWeaponInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	Slots.SetNum(NumSlots);

	// The reference-pose correction (see HandAttachOffset) left the guns rolled ~168 deg about the barrel (upside
	// down) in the aiming pose: measured in game with DebugLogWeapon, roll them back so the grip points down.
	HandAttachOffset.SetRotation(HandAttachOffset.GetRotation() * FQuat(FVector::YAxisVector, FMath::DegreesToRadians(167.58f)));
}

AWeaponBase* UWeaponInventoryComponent::AddWeapon(UWeaponData* WeaponData, int32 Ammo)
{
	AActor* Owner = GetOwner();
	if (WeaponData == nullptr || Owner == nullptr)
	{
		return nullptr;
	}
	Slots.SetNum(NumSlots);

	// Prefer an empty slot; otherwise the new weapon replaces the active one.
	int32 TargetSlot = Slots.IndexOfByKey(nullptr);
	if (TargetSlot == INDEX_NONE)
	{
		TargetSlot = ActiveSlot;
	}

	if (AWeaponBase* OldWeapon = Slots[TargetSlot])
	{
		OldWeapon->Destroy();
		Slots[TargetSlot] = nullptr;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = Owner;
	SpawnParams.Instigator = Cast<APawn>(Owner);
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AWeaponBase* Weapon = GetWorld()->SpawnActor<AWeaponBase>(AWeaponBase::StaticClass(), Owner->GetActorTransform(), SpawnParams);
	if (Weapon == nullptr)
	{
		return nullptr;
	}
	Weapon->InitializeWeapon(WeaponData, Ammo);

	USceneComponent* AttachParent = Owner->GetRootComponent();
	FName Socket = NAME_None;
	if (const ACharacter* Character = Cast<ACharacter>(Owner))
	{
		USkeletalMeshComponent* CharacterMesh = Character->GetMesh();
		if (CharacterMesh && CharacterMesh->DoesSocketExist(HandSocketName))
		{
			AttachParent = CharacterMesh;
			Socket = HandSocketName;
		}
		else if (CharacterMesh && CharacterMesh->DoesSocketExist(FallbackHandSocketName))
		{
			AttachParent = CharacterMesh;
			Socket = FallbackHandSocketName;
		}
	}
	Weapon->AttachToComponent(AttachParent, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Socket);
	if (Socket != NAME_None)
	{
		// Rotation and location only: the root's scale is the weapon's MeshScale.
		Weapon->SetActorRelativeLocation(HandAttachOffset.GetLocation());
		Weapon->SetActorRelativeRotation(HandAttachOffset.GetRotation());
	}

	Slots[TargetSlot] = Weapon;
	EquipSlot(TargetSlot);
	return Weapon;
}

void UWeaponInventoryComponent::SwitchWeapon()
{
	for (int32 Offset = 1; Offset < NumSlots; ++Offset)
	{
		const int32 Candidate = (ActiveSlot + Offset) % NumSlots;
		if (Slots.IsValidIndex(Candidate) && Slots[Candidate] != nullptr)
		{
			EquipSlot(Candidate);
			return;
		}
	}
}

void UWeaponInventoryComponent::EquipSlot(int32 SlotIndex)
{
	ActiveSlot = SlotIndex;
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		if (Slots[Index] != nullptr)
		{
			Slots[Index]->SetEquipped(Index == ActiveSlot);
		}
	}
	OnInventoryChanged.Broadcast();
}

bool UWeaponInventoryComponent::FireActiveWeapon(const FVector& Direction)
{
	AWeaponBase* Weapon = GetActiveWeapon();
	return Weapon != nullptr && Weapon->TryFire(Direction);
}

int32 UWeaponInventoryComponent::AddAmmoFraction(float Fraction)
{
	int32 TotalAdded = 0;
	for (AWeaponBase* Weapon : Slots)
	{
		if (Weapon != nullptr && !Weapon->HasInfiniteAmmo())
		{
			TotalAdded += Weapon->AddAmmo(FMath::CeilToInt(Weapon->GetMaxAmmo() * Fraction));
		}
	}
	if (TotalAdded > 0)
	{
		OnInventoryChanged.Broadcast();
	}
	return TotalAdded;
}

AWeaponBase* UWeaponInventoryComponent::GetActiveWeapon() const
{
	return GetWeaponInSlot(ActiveSlot);
}

AWeaponBase* UWeaponInventoryComponent::GetWeaponInSlot(int32 SlotIndex) const
{
	return Slots.IsValidIndex(SlotIndex) ? Slots[SlotIndex].Get() : nullptr;
}

void UWeaponInventoryComponent::ClearWeapons()
{
	for (TObjectPtr<AWeaponBase>& Weapon : Slots)
	{
		if (Weapon != nullptr)
		{
			Weapon->Destroy();
			Weapon = nullptr;
		}
	}
	ActiveSlot = 0;
	OnInventoryChanged.Broadcast();
}

void UWeaponInventoryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (EndPlayReason == EEndPlayReason::Destroyed)
	{
		ClearWeapons();
	}
	Super::EndPlay(EndPlayReason);
}
