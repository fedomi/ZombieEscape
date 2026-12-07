// Copyright Epic Games, Inc. All Rights Reserved.

#include "Items/Pickups.h"

#include "Components/StaticMeshComponent.h"
#include "Core/CombatLibrary.h"
#include "Core/HealthComponent.h"
#include "Core/ZombieEscapeGameMode.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Player/ZombieEscapeCharacter.h"
#include "UObject/ConstructorHelpers.h"
#include "Items/PassiveItemData.h"
#include "Player/PlayerStatsComponent.h"
#include "Weapons/WeaponBase.h"
#include "Weapons/WeaponData.h"
#include "Weapons/WeaponInventoryComponent.h"

// ---------------------------------------------------------------------------
// Weapon
// ---------------------------------------------------------------------------

AWeaponPickup::AWeaponPickup()
{
	bAutoPickup = false;
	PickupDelay = 0.f;
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, 20.f));
}

void AWeaponPickup::SetWeaponData(UWeaponData* InData, int32 InAmmo)
{
	WeaponData = InData;
	Ammo = InAmmo;
	RefreshVisuals();
}

void AWeaponPickup::BeginPlay()
{
	if (WeaponData == nullptr)
	{
		if (const AZombieEscapeGameMode* GameMode = GetWorld()->GetAuthGameMode<AZombieEscapeGameMode>())
		{
			WeaponData = GameMode->GetRandomLootWeapon();
		}
	}
	RefreshVisuals();

	Super::BeginPlay();

	if (WeaponData == nullptr)
	{
		Destroy();
	}
}

void AWeaponPickup::RefreshVisuals()
{
	if (WeaponData == nullptr)
	{
		return;
	}
	if (WeaponData->Mesh != nullptr)
	{
		Mesh->SetStaticMesh(WeaponData->Mesh);
	}
	// Floor pickups are shown a bit bigger than in the hand so they read from the top-down camera.
	Mesh->SetRelativeScale3D(WeaponData->MeshScale * 1.5f);
	Mesh->SetRelativeRotation(FRotator(FloorPitch, 0.f, 0.f));
	UCombatLibrary::TintMeshSlots(Mesh, WeaponData->MeshSlotColors, WeaponData->Color);
}

FText AWeaponPickup::GetPromptText() const
{
	return WeaponData ? WeaponData->DisplayName : FText::GetEmpty();
}

bool AWeaponPickup::ApplyPickup(AZombieEscapeCharacter* Character)
{
	UWeaponInventoryComponent* Inventory = Character->GetWeaponInventory();
	return WeaponData != nullptr && Inventory != nullptr && Inventory->AddWeapon(WeaponData, Ammo) != nullptr;
}

// ---------------------------------------------------------------------------
// Ammo
// ---------------------------------------------------------------------------

AAmmoPickup::AAmmoPickup()
{
	// Blender model imported by Tools/Python/setup_item_meshes.py (crate of rounds, 36 cm); falls back to a box.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> AmmoBoxMesh(TEXT("/Game/Art/AmmoBox/SM_AmmoBox.SM_AmmoBox"));
	if (AmmoBoxMesh.Succeeded())
	{
		Mesh->SetStaticMesh(AmmoBoxMesh.Object);
		Mesh->SetRelativeScale3D(FVector::OneVector);
	}
	else
	{
		Mesh->SetRelativeScale3D(FVector(0.35f, 0.25f, 0.2f));
	}
	bMagnetic = true;
}

void AAmmoPickup::BeginPlay()
{
	Super::BeginPlay();
	if (Mesh->GetNumMaterials() > 1)
	{
		UCombatLibrary::TintMeshSlots(Mesh, AmmoBoxColors, AmmoBoxColors.IsEmpty() ? FLinearColor::Green : AmmoBoxColors[0]);
	}
	else
	{
		SetMeshColor(FLinearColor(0.35f, 0.55f, 0.15f));
	}
}

FText AAmmoPickup::GetPromptText() const
{
	return NSLOCTEXT("Pickup", "Ammo", "Municion");
}

bool AAmmoPickup::ApplyPickup(AZombieEscapeCharacter* Character)
{
	UWeaponInventoryComponent* Inventory = Character->GetWeaponInventory();
	return Inventory != nullptr && Inventory->AddAmmoFraction(AmmoFraction) > 0;
}

bool AAmmoPickup::CanBeAttractedBy(const AZombieEscapeCharacter* Character) const
{
	const UWeaponInventoryComponent* Inventory = Character->GetWeaponInventory();
	if (Inventory == nullptr)
	{
		return false;
	}
	for (int32 SlotIndex = 0; SlotIndex < UWeaponInventoryComponent::NumSlots; ++SlotIndex)
	{
		const AWeaponBase* Weapon = Inventory->GetWeaponInSlot(SlotIndex);
		if (Weapon != nullptr && !Weapon->IsAmmoFull())
		{
			return true;
		}
	}
	return false;
}

// ---------------------------------------------------------------------------
// Coin
// ---------------------------------------------------------------------------

ACoinPickup::ACoinPickup()
{
	// Blender model (rim and embossed star), imported by Tools/Python/setup_coin_mesh.py: 25 cm wide, lying flat.
	// Falls back to a flattened engine cylinder of the same size.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CoinMesh(TEXT("/Game/Art/Coin/SM_Coin.SM_Coin"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CoinMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CoinMesh.Object);
		Mesh->SetRelativeScale3D(FVector::OneVector);
	}
	else if (CylinderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CylinderMesh.Object);
		Mesh->SetRelativeScale3D(FVector(0.25f, 0.25f, 0.05f));
	}
	SpinSpeed = 180.f;
	bMagnetic = true;

	// Created by Tools/Python/setup_coin_material.py.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> CoinMat(TEXT("/Game/Art/Materials/M_CoinGlow.M_CoinGlow"));
	CoinMaterial = CoinMat.Object;
}

void ACoinPickup::BeginPlay()
{
	Super::BeginPlay();
	// Tilted towards the sky: spinning around the vertical axis, the face stays readable from the top-down camera.
	Mesh->SetRelativeRotation(FRotator(0.f, 0.f, CoinTilt));
	Mesh->SetRelativeScale3D(Mesh->GetRelativeScale3D() * CoinScale);
	// Slot 0 is the coin; the Blender model has a slot 1 for the embossed star, tinted apart so it reads by colour.
	if (CoinMaterial != nullptr)
	{
		for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
		{
			Mesh->SetMaterial(Slot, CoinMaterial);
		}
	}
	SetMeshColor(CoinColor);
	if (Mesh->GetNumMaterials() > 1)
	{
		UCombatLibrary::TintMesh(Mesh, StarColor, 1);
	}
}

bool ACoinPickup::ApplyPickup(AZombieEscapeCharacter* Character)
{
	Character->AddCoins(Value);
	return true;
}

// ---------------------------------------------------------------------------
// Key
// ---------------------------------------------------------------------------

AKeyPickup::AKeyPickup()
{
	// Blender model imported by Tools/Python/setup_item_meshes.py: 40 cm long, lying flat, bow towards -X.
	// Falls back to a small flattened cube.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> KeyMesh(TEXT("/Game/Art/Key/SM_Key.SM_Key"));
	if (KeyMesh.Succeeded())
	{
		Mesh->SetStaticMesh(KeyMesh.Object);
		Mesh->SetRelativeScale3D(FVector::OneVector);
	}
	else
	{
		Mesh->SetRelativeScale3D(FVector(0.4f, 0.15f, 0.05f));
	}
	SpinSpeed = 120.f;
	bMagnetic = true;

	// Same unlit "Color" material as the coins (Tools/Python/setup_coin_material.py).
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GlowMaterial(TEXT("/Game/Art/Materials/M_CoinGlow.M_CoinGlow"));
	KeyMaterial = GlowMaterial.Object;
}

void AKeyPickup::BeginPlay()
{
	Super::BeginPlay();
	Mesh->SetRelativeRotation(FRotator(0.f, 0.f, KeyTilt));
	Mesh->SetRelativeScale3D(Mesh->GetRelativeScale3D() * KeyScale);
	if (KeyMaterial != nullptr)
	{
		for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
		{
			Mesh->SetMaterial(Slot, KeyMaterial);
		}
	}
	SetMeshColor(KeyColor);
}

bool AKeyPickup::ApplyPickup(AZombieEscapeCharacter* Character)
{
	Character->AddKeys(1);
	return true;
}

// ---------------------------------------------------------------------------
// Dynamite
// ---------------------------------------------------------------------------

ADynamitePickup::ADynamitePickup()
{
	// Same Blender model as the placed dynamite (ADynamite): 27 cm bundle of three sticks along X.
	// Falls back to a small red cylinder.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> DynamiteMesh(TEXT("/Game/Art/Dynamite/SM_Dynamite.SM_Dynamite"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (DynamiteMesh.Succeeded())
	{
		Mesh->SetStaticMesh(DynamiteMesh.Object);
		Mesh->SetRelativeScale3D(FVector::OneVector);
	}
	else if (CylinderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CylinderMesh.Object);
		Mesh->SetRelativeScale3D(FVector(0.1f, 0.1f, 0.25f));
	}
	SpinSpeed = 120.f;

	// Created by Tools/Python/setup_toon_style.py: lit flat colour with a "Color" parameter.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> LitMaterial(TEXT("/Game/Art/Materials/M_RoomFloor.M_RoomFloor"));
	DynamiteMaterial = LitMaterial.Object;

	SlotColors = {
		FLinearColor(0.85f, 0.08f, 0.05f),
		FLinearColor(0.1f, 0.08f, 0.07f),
		FLinearColor(0.85f, 0.8f, 0.65f),
		FLinearColor(1.f, 0.6f, 0.1f)
	};
}

void ADynamitePickup::BeginPlay()
{
	Super::BeginPlay();
	Mesh->SetRelativeScale3D(Mesh->GetRelativeScale3D() * DynamiteScale);
	if (Mesh->GetNumMaterials() > 1 && DynamiteMaterial != nullptr)
	{
		for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
		{
			Mesh->SetMaterial(Slot, DynamiteMaterial);
		}
	}
	UCombatLibrary::TintMeshSlots(Mesh, SlotColors, FLinearColor(0.85f, 0.08f, 0.05f));
}

bool ADynamitePickup::ApplyPickup(AZombieEscapeCharacter* Character)
{
	Character->AddDynamite(Amount);
	return true;
}

// ---------------------------------------------------------------------------
// Health
// ---------------------------------------------------------------------------

AHealthPickup::AHealthPickup()
{
	// Blender model imported by Tools/Python/setup_item_meshes.py: 40 x 30 x 20 cm white box with a red cross.
	// Falls back to a red engine sphere.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> MedkitMesh(TEXT("/Game/Art/Medkit/SM_Medkit.SM_Medkit"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (MedkitMesh.Succeeded())
	{
		Mesh->SetStaticMesh(MedkitMesh.Object);
		Mesh->SetRelativeScale3D(FVector::OneVector);
	}
	else if (SphereMesh.Succeeded())
	{
		Mesh->SetStaticMesh(SphereMesh.Object);
		Mesh->SetRelativeScale3D(FVector(0.3f));
	}

	// Created by Tools/Python/setup_toon_style.py: lit flat colour with a "Color" parameter.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> LitMaterial(TEXT("/Game/Art/Materials/M_RoomFloor.M_RoomFloor"));
	MedkitMaterial = LitMaterial.Object;
}

void AHealthPickup::BeginPlay()
{
	Super::BeginPlay();
	// Slot 0 is the box, slot 1 the cross; the fallback sphere has a single slot and shows as a red ball.
	const bool bMedkitModel = Mesh->GetNumMaterials() > 1;
	if (bMedkitModel && MedkitMaterial != nullptr)
	{
		for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
		{
			Mesh->SetMaterial(Slot, MedkitMaterial);
		}
	}
	SetMeshColor(bMedkitModel ? BoxColor : CrossColor);
	if (bMedkitModel)
	{
		UCombatLibrary::TintMesh(Mesh, CrossColor, 1);
	}
}

FText AHealthPickup::GetPromptText() const
{
	return NSLOCTEXT("Pickup", "Health", "Botiquin");
}

bool AHealthPickup::ApplyPickup(AZombieEscapeCharacter* Character)
{
	UHealthComponent* Health = Character->GetHealthComponent();
	return Health != nullptr && Health->Heal(HealAmount) > 0.f;
}

// ---------------------------------------------------------------------------
// Passive item
// ---------------------------------------------------------------------------

APassiveItemPickup::APassiveItemPickup()
{
	bAutoPickup = false;
	PickupDelay = 0.f;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		Mesh->SetStaticMesh(SphereMesh.Object);
	}
	Mesh->SetRelativeScale3D(FVector(0.35f));
	// Treasure, boss reward and shop items always stand on the stone pedestal (APickupBase).
	bOnPedestal = true;
}

void APassiveItemPickup::SetItemData(UPassiveItemData* InItem)
{
	Item = InItem;
	RefreshVisuals();
}

void APassiveItemPickup::BeginPlay()
{
	if (Item == nullptr)
	{
		if (const AZombieEscapeGameMode* GameMode = GetWorld()->GetAuthGameMode<AZombieEscapeGameMode>())
		{
			Item = GameMode->GetRandomPassiveItem();
		}
	}
	RefreshVisuals();

	Super::BeginPlay();

	if (Item == nullptr)
	{
		Destroy();
	}
}

void APassiveItemPickup::RefreshVisuals()
{
	if (Item == nullptr)
	{
		return;
	}
	if (Item->Mesh != nullptr)
	{
		Mesh->SetStaticMesh(Item->Mesh);
		Mesh->SetRelativeScale3D(FVector(ItemModelScale));
	}
	UCombatLibrary::TintMeshSlots(Mesh, Item->MeshSlotColors, Item->Color);
}

int32 APassiveItemPickup::GetDefaultShopPrice() const
{
	return Item ? Item->Price : 15;
}

FText APassiveItemPickup::GetPromptText() const
{
	return Item ? Item->DisplayName : FText::GetEmpty();
}

FText APassiveItemPickup::GetDescription() const
{
	return Item ? Item->Description : FText::GetEmpty();
}

bool APassiveItemPickup::ApplyPickup(AZombieEscapeCharacter* Character)
{
	UPlayerStatsComponent* Stats = Character->GetPlayerStats();
	if (Item == nullptr || Stats == nullptr)
	{
		return false;
	}
	Stats->AddPassiveItem(Item);
	return true;
}
