// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/ZEWidgets.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WrapBox.h"
#include "Core/GameFeedback.h"
#include "Core/HealthComponent.h"
#include "Core/ZombieEscapeGameInstance.h"
#include "Core/ZombieEscapeGameMode.h"
#include "Enemies/ZombieBosses.h"
#include "EngineUtils.h"
#include "Items/PassiveItemData.h"
#include "Items/PickupBase.h"
#include "Items/Pickups.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Levels/DungeonGenerator.h"
#include "Levels/DungeonRoom.h"
#include "Player/PlayerStatsComponent.h"
#include "Player/ZombieEscapeCharacter.h"
#include "Player/ZombieEscapePlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Weapons/WeaponBase.h"
#include "Weapons/WeaponData.h"
#include "Weapons/WeaponInventoryComponent.h"

namespace ZEUI
{
	const FLinearColor PanelColor(0.f, 0.f, 0.f, 0.55f);
	const FLinearColor Accent(0.85f, 0.12f, 0.08f);
	const FLinearColor Gold(1.f, 0.78f, 0.15f);

	UTextBlock* MakeText(UWidgetTree* Tree, const FText& Text, int32 Size, const FLinearColor& Color = FLinearColor::White,
		ETextJustify::Type Justify = ETextJustify::Left)
	{
		UTextBlock* Block = Tree->ConstructWidget<UTextBlock>();
		Block->SetText(Text);
		FSlateFontInfo Font = Block->GetFont();
		Font.Size = Size;
		Block->SetFont(Font);
		Block->SetColorAndOpacity(FSlateColor(Color));
		Block->SetJustification(Justify);
		Block->SetShadowOffset(FVector2D(1.f, 1.f));
		Block->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
		return Block;
	}

	UBorder* MakePanel(UWidgetTree* Tree, UWidget* Content, const FLinearColor& Color, const FMargin& Padding = FMargin(8.f))
	{
		UBorder* Border = Tree->ConstructWidget<UBorder>();
		Border->SetBrushColor(Color);
		Border->SetPadding(Padding);
		if (Content)
		{
			Border->SetContent(Content);
		}
		return Border;
	}

	UCanvasPanelSlot* AddToCanvas(UCanvasPanel* Canvas, UWidget* Widget, const FAnchors& Anchors, const FVector2D& Alignment,
		const FVector2D& Position, const FVector2D& Size = FVector2D::ZeroVector)
	{
		UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Widget);
		Slot->SetAnchors(Anchors);
		Slot->SetAlignment(Alignment);
		Slot->SetPosition(Position);
		if (Size.IsZero())
		{
			Slot->SetAutoSize(true);
		}
		else
		{
			Slot->SetSize(Size);
		}
		return Slot;
	}

	FText FormatTime(float Seconds)
	{
		const int32 Total = FMath::Max(0, FMath::FloorToInt(Seconds));
		return FText::FromString(FString::Printf(TEXT("%02d:%02d"), Total / 60, Total % 60));
	}
}

// ---------------------------------------------------------------------------
// Minimap
// ---------------------------------------------------------------------------

void UZEMinimapWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!Generator.IsValid())
	{
		TActorIterator<ADungeonGenerator> It(GetWorld());
		Generator = It ? *It : nullptr;
	}
}

int32 UZEMinimapWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	const ADungeonGenerator* Gen = Generator.Get();
	if (Gen == nullptr || Gen->GetLayout().Rooms.Num() == 0)
	{
		return LayerId;
	}

	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const FVector2f Size = FVector2f(AllottedGeometry.GetLocalSize());
	constexpr int32 Radius = 5;
	const float Step = FMath::Min(Size.X, Size.Y) / (2 * Radius + 1);
	const float Cell = Step * 0.8f;

	auto Box = [&](const FVector2f& Pos, const FVector2f& BoxSize, const FLinearColor& Color, int32 Layer)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(BoxSize, FSlateLayoutTransform(Pos)),
			White, ESlateDrawEffect::None, Color * InWidgetStyle.GetColorAndOpacityTint());
	};

	Box(FVector2f::ZeroVector, Size, FLinearColor(0.f, 0.f, 0.f, 0.45f), LayerId + 1);

	// Grid +X (north) is screen up, +Y (east) is screen right, like the camera.
	auto CellPos = [&](const FIntPoint& GridCell)
	{
		return FVector2f((GridCell.Y + Radius) * Step + (Step - Cell) * 0.5f, (Radius - GridCell.X) * Step + (Step - Cell) * 0.5f);
	};

	for (const FDungeonRoomData& Room : Gen->GetLayout().Rooms)
	{
		if (!Gen->IsRoomDiscovered(Room.Cell))
		{
			continue;
		}
		const FVector2f Pos = CellPos(Room.Cell);
		const bool bVisited = Gen->IsRoomVisited(Room.Cell);

		for (int32 Dir = 0; Dir < DungeonDirection::Count; ++Dir)
		{
			const EDungeonDirection Direction = EDungeonDirection(Dir);
			if (Room.HasDoor(Direction) && Gen->IsRoomDiscovered(Room.Cell + DungeonDirection::ToOffset(Direction)))
			{
				const FIntPoint Offset = DungeonDirection::ToOffset(Direction);
				const FVector2f Center = Pos + FVector2f(Cell * 0.5f) + FVector2f(Offset.Y * Step * 0.5f, -Offset.X * Step * 0.5f);
				Box(Center - FVector2f(2.5f), FVector2f(5.f), FLinearColor(0.6f, 0.6f, 0.6f, 0.9f), LayerId + 2);
			}
		}

		FLinearColor Fill = bVisited ? FLinearColor(0.55f, 0.55f, 0.55f, 0.95f) : FLinearColor(0.2f, 0.2f, 0.2f, 0.9f);
		if (Room.Type != EDungeonRoomType::Combat && Room.Type != EDungeonRoomType::Start)
		{
			Fill = ADungeonRoom::GetRoomTypeColor(Room.Type) * 1.7f;
			Fill.A = bVisited ? 1.f : 0.7f;
		}
		if (Room.Cell == Gen->GetCurrentCell())
		{
			Box(Pos - FVector2f(2.f), FVector2f(Cell + 4.f), FLinearColor::White, LayerId + 2);
		}
		Box(Pos, FVector2f(Cell), Fill, LayerId + 3);
	}
	return LayerId + 3;
}

// ---------------------------------------------------------------------------
// Game HUD
// ---------------------------------------------------------------------------

TSharedRef<SWidget> UZEGameHUDWidget::RebuildWidget()
{
	if (WidgetTree == nullptr)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (WidgetTree->RootWidget == nullptr)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UZEGameHUDWidget::BuildTree()
{
	using namespace ZEUI;
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Canvas;

	// Damage flash (full screen, under everything else).
	DamageFlash = MakePanel(WidgetTree, nullptr, FLinearColor(0.8f, 0.f, 0.f, 1.f), FMargin(0.f));
	DamageFlash->SetRenderOpacity(0.f);
	DamageFlash->SetVisibility(ESlateVisibility::HitTestInvisible);
	AddToCanvas(Canvas, DamageFlash, FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D::ZeroVector, FVector2D::ZeroVector)->SetOffsets(FMargin(0.f));

	// --- Top left: health, weapons, coins, items ---
	UVerticalBox* LeftColumn = WidgetTree->ConstructWidget<UVerticalBox>();

	UVerticalBox* HealthBox = WidgetTree->ConstructWidget<UVerticalBox>();
	HealthBar = WidgetTree->ConstructWidget<UProgressBar>();
	HealthBar->SetFillColorAndOpacity(FLinearColor(0.8f, 0.08f, 0.08f));
	USizeBox* HealthSize = WidgetTree->ConstructWidget<USizeBox>();
	HealthSize->SetWidthOverride(320.f);
	HealthSize->SetHeightOverride(22.f);
	HealthSize->SetContent(HealthBar);
	HealthBox->AddChildToVerticalBox(HealthSize);
	HealthText = MakeText(WidgetTree, FText::GetEmpty(), 13);
	HealthBox->AddChildToVerticalBox(HealthText);
	LeftColumn->AddChildToVerticalBox(MakePanel(WidgetTree, HealthBox, PanelColor));

	for (int32 SlotIndex = 0; SlotIndex < UWeaponInventoryComponent::NumSlots; ++SlotIndex)
	{
		UTextBlock* Text = MakeText(WidgetTree, FText::GetEmpty(), 15);
		UBorder* Panel = MakePanel(WidgetTree, Text, PanelColor, FMargin(10.f, 5.f));
		UVerticalBoxSlot* BoxSlot = LeftColumn->AddChildToVerticalBox(Panel);
		BoxSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
		WeaponSlots.Add(Panel);
		WeaponTexts.Add(Text);
	}

	CoinsText = MakeText(WidgetTree, FText::GetEmpty(), 18, Gold);
	LeftColumn->AddChildToVerticalBox(CoinsText)->SetPadding(FMargin(4.f, 8.f, 0.f, 0.f));
	KeysText = MakeText(WidgetTree, FText::GetEmpty(), 18, FLinearColor(0.55f, 0.85f, 1.f));
	LeftColumn->AddChildToVerticalBox(KeysText)->SetPadding(FMargin(4.f, 2.f, 0.f, 0.f));
	DynamiteText = MakeText(WidgetTree, FText::GetEmpty(), 18, FLinearColor(1.f, 0.45f, 0.35f));
	LeftColumn->AddChildToVerticalBox(DynamiteText)->SetPadding(FMargin(4.f, 2.f, 0.f, 0.f));

	ItemsBox = WidgetTree->ConstructWidget<UWrapBox>();
	ItemsBox->SetInnerSlotPadding(FVector2D(4.f, 4.f));
	USizeBox* ItemsSize = WidgetTree->ConstructWidget<USizeBox>();
	ItemsSize->SetWidthOverride(340.f);
	ItemsSize->SetContent(ItemsBox);
	LeftColumn->AddChildToVerticalBox(ItemsSize)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

	AddToCanvas(Canvas, LeftColumn, FAnchors(0.f, 0.f), FVector2D::ZeroVector, FVector2D(28.f, 28.f));

	// --- Top right: level + minimap ---
	UVerticalBox* RightColumn = WidgetTree->ConstructWidget<UVerticalBox>();
	LevelText = MakeText(WidgetTree, FText::GetEmpty(), 18, FLinearColor::White, ETextJustify::Right);
	RightColumn->AddChildToVerticalBox(LevelText)->SetHorizontalAlignment(HAlign_Right);
	USizeBox* MapSize = WidgetTree->ConstructWidget<USizeBox>();
	MapSize->SetWidthOverride(250.f);
	MapSize->SetHeightOverride(250.f);
	MapSize->SetContent(WidgetTree->ConstructWidget<UZEMinimapWidget>(UZEMinimapWidget::StaticClass()));
	RightColumn->AddChildToVerticalBox(MapSize)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	AddToCanvas(Canvas, RightColumn, FAnchors(1.f, 0.f), FVector2D(1.f, 0.f), FVector2D(-28.f, 28.f));

	// --- Top centre: boss bar ---
	BossPanel = WidgetTree->ConstructWidget<UVerticalBox>();
	BossName = MakeText(WidgetTree, FText::GetEmpty(), 20, FLinearColor(1.f, 0.85f, 0.8f), ETextJustify::Center);
	BossPanel->AddChildToVerticalBox(BossName)->SetHorizontalAlignment(HAlign_Center);
	BossBar = WidgetTree->ConstructWidget<UProgressBar>();
	BossBar->SetFillColorAndOpacity(FLinearColor(0.55f, 0.05f, 0.35f));
	USizeBox* BossSize = WidgetTree->ConstructWidget<USizeBox>();
	BossSize->SetWidthOverride(560.f);
	BossSize->SetHeightOverride(18.f);
	BossSize->SetContent(BossBar);
	BossPanel->AddChildToVerticalBox(BossSize);
	BossPanel->SetVisibility(ESlateVisibility::Collapsed);
	AddToCanvas(Canvas, BossPanel, FAnchors(0.5f, 0.f), FVector2D(0.5f, 0.f), FVector2D(0.f, 28.f));

	// --- Bottom centre: interaction prompt ---
	UVerticalBox* PromptBox = WidgetTree->ConstructWidget<UVerticalBox>();
	PromptText = MakeText(WidgetTree, FText::GetEmpty(), 20, FLinearColor::White, ETextJustify::Center);
	PromptBox->AddChildToVerticalBox(PromptText)->SetHorizontalAlignment(HAlign_Center);
	PromptDescription = MakeText(WidgetTree, FText::GetEmpty(), 14, FLinearColor(0.8f, 0.8f, 0.8f), ETextJustify::Center);
	PromptBox->AddChildToVerticalBox(PromptDescription)->SetHorizontalAlignment(HAlign_Center);
	PromptPanel = MakePanel(WidgetTree, PromptBox, PromptBackgroundColor, FMargin(16.f, 8.f));
	PromptPanel->SetVisibility(ESlateVisibility::Collapsed);
	AddToCanvas(Canvas, PromptPanel, FAnchors(0.5f, 1.f), FVector2D(0.5f, 1.f), FVector2D(0.f, -90.f));
}

void UZEGameHUDWidget::RefreshItems(const UPlayerStatsComponent* Stats)
{
	using namespace ZEUI;
	ItemsBox->ClearChildren();
	for (const UPassiveItemData* Item : Stats->GetItems())
	{
		if (Item == nullptr)
		{
			continue;
		}
		UTextBlock* Text = MakeText(WidgetTree, Item->DisplayName, 11);
		FLinearColor Color = Item->Color * 0.6f;
		Color.A = 0.9f;
		UBorder* Chip = MakePanel(WidgetTree, Text, Color, FMargin(6.f, 2.f));
		Chip->SetToolTipText(Item->Description);
		ItemsBox->AddChildToWrapBox(Chip);
	}
	ShownItemCount = Stats->GetItems().Num();
}

void UZEGameHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	using namespace ZEUI;

	const AZombieEscapeCharacter* Player = Cast<AZombieEscapeCharacter>(GetOwningPlayerPawn());
	if (Player != nullptr)
	{
		// Health + damage flash.
		if (const UHealthComponent* Health = Player->GetHealthComponent())
		{
			const float Current = Health->GetCurrentHealth();
			HealthBar->SetPercent(Health->GetHealthPercent());
			HealthText->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), FMath::CeilToInt(Current), FMath::RoundToInt(Health->GetMaxHealth()))));
			if (LastHealth >= 0.f && Current < LastHealth)
			{
				FlashAlpha = FMath::Clamp((LastHealth - Current) / 25.f, 0.25f, 0.55f);
			}
			LastHealth = Current;
		}

		// Weapons.
		if (const UWeaponInventoryComponent* Inventory = Player->GetWeaponInventory())
		{
			for (int32 SlotIndex = 0; SlotIndex < WeaponTexts.Num(); ++SlotIndex)
			{
				const AWeaponBase* Weapon = Inventory->GetWeaponInSlot(SlotIndex);
				const bool bActive = Weapon != nullptr && SlotIndex == Inventory->GetActiveSlot();
				FText Label = FText::FromString(FString::Printf(TEXT("%d  --"), SlotIndex + 1));
				FLinearColor Color(0.5f, 0.5f, 0.5f);
				if (Weapon != nullptr && Weapon->GetWeaponData() != nullptr)
				{
					const FString Ammo = Weapon->HasInfiniteAmmo() ? FString(TEXT("inf.")) : FString::Printf(TEXT("%d / %d"), Weapon->GetAmmo(), Weapon->GetMaxAmmo());
					Label = FText::FromString(FString::Printf(TEXT("%d  %s   %s"), SlotIndex + 1, *Weapon->GetWeaponData()->DisplayName.ToString(), *Ammo));
					Color = Weapon->HasAmmo() ? FLinearColor::White : FLinearColor(1.f, 0.35f, 0.25f);
				}
				WeaponTexts[SlotIndex]->SetText(Label);
				WeaponTexts[SlotIndex]->SetColorAndOpacity(FSlateColor(Color));
				FLinearColor SlotColor = PanelColor;
				if (bActive)
				{
					SlotColor = Weapon->GetWeaponData()->Color * 0.45f;
					SlotColor.A = 0.85f;
				}
				WeaponSlots[SlotIndex]->SetBrushColor(SlotColor);
			}
		}

		CoinsText->SetText(FText::Format(NSLOCTEXT("HUD", "Coins", "Monedas: {0}"), FText::AsNumber(Player->GetCoins())));
		KeysText->SetText(FText::Format(NSLOCTEXT("HUD", "Keys", "Llaves: {0}"), FText::AsNumber(Player->GetKeys())));
		DynamiteText->SetText(FText::Format(NSLOCTEXT("HUD", "Dynamite", "Dinamita [Q]: {0}"), FText::AsNumber(Player->GetDynamite())));

		if (const UPlayerStatsComponent* Stats = Player->GetPlayerStats())
		{
			if (Stats->GetItems().Num() != ShownItemCount)
			{
				RefreshItems(Stats);
			}
		}

		// Prompt.
		if (const APickupBase* Pickup = Player->GetInteractablePickup())
		{
			PromptText->SetText(FText::Format(NSLOCTEXT("HUD", "Prompt", "[E / RB]  {0}"), Pickup->GetFullPromptText()));
			const APassiveItemPickup* ItemPickup = Cast<APassiveItemPickup>(Pickup);
			PromptDescription->SetText(ItemPickup ? ItemPickup->GetDescription() : FText::GetEmpty());
		}
		else
		{
			// Locked treasure door within reach (or nothing).
			const ADungeonGenerator* Gen = Generator.Get();
			PromptText->SetText(Gen ? Gen->GetLockedDoorPrompt(Player) : FText::GetEmpty());
			PromptDescription->SetText(FText::GetEmpty());
		}
		PromptPanel->SetVisibility(PromptText->GetText().IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		PromptDescription->SetVisibility(PromptDescription->GetText().IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}

	FlashAlpha = FMath::FInterpTo(FlashAlpha, 0.f, InDeltaTime, 6.f);
	DamageFlash->SetRenderOpacity(FlashAlpha);

	// Level.
	if (!Generator.IsValid())
	{
		TActorIterator<ADungeonGenerator> It(GetWorld());
		Generator = It ? *It : nullptr;
	}
	if (const ADungeonGenerator* Gen = Generator.Get())
	{
		LevelText->SetText(FText::Format(NSLOCTEXT("HUD", "Level", "Nivel {0} / {1}"), FText::AsNumber(Gen->GetCurrentLevel()), FText::AsNumber(Gen->GetMaxLevels())));
	}

	// Boss bar.
	const AZombieEscapeGameMode* GameMode = GetWorld()->GetAuthGameMode<AZombieEscapeGameMode>();
	const AZombieBoss* Boss = GameMode ? GameMode->GetActiveBoss() : nullptr;
	if (Boss != nullptr && !Boss->IsDead() && Boss->GetHealthComponent())
	{
		BossPanel->SetVisibility(ESlateVisibility::HitTestInvisible);
		FText Name = Boss->GetBossName();
		if (Boss->IsArmorExposed())
		{
			Name = FText::Format(NSLOCTEXT("HUD", "Exposed", "{0}  -  ARMADURA ABIERTA"), Name);
		}
		BossName->SetText(Name);
		BossBar->SetPercent(Boss->GetHealthComponent()->GetHealthPercent());
	}
	else
	{
		BossPanel->SetVisibility(ESlateVisibility::Collapsed);
	}
}

// ---------------------------------------------------------------------------
// Menus
// ---------------------------------------------------------------------------

void UZEMenuButtonHandler::HandleClicked()
{
	if (Menu != nullptr)
	{
		Menu->HandleAction(Action);
	}
}

void UZEMenuWidget::Setup(const FText& InTitle, const FText& InBody, const FLinearColor& InTitleColor,
	const TArray<TPair<FText, EZEMenuAction>>& InButtons, float InBackgroundOpacity)
{
	Title = InTitle;
	Body = InBody;
	TitleColor = InTitleColor;
	ButtonSpecs = InButtons;
	BackgroundOpacity = InBackgroundOpacity;
}

TSharedRef<SWidget> UZEMenuWidget::RebuildWidget()
{
	if (WidgetTree == nullptr)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (WidgetTree->RootWidget == nullptr)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UZEMenuWidget::BuildTree()
{
	using namespace ZEUI;
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Canvas;

	UBorder* Background = MakePanel(WidgetTree, nullptr, FLinearColor(0.02f, 0.01f, 0.01f, BackgroundOpacity), FMargin(0.f));
	AddToCanvas(Canvas, Background, FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D::ZeroVector, FVector2D::ZeroVector)->SetOffsets(FMargin(0.f));

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	Column->AddChildToVerticalBox(MakeText(WidgetTree, Title, 54, TitleColor, ETextJustify::Center))->SetHorizontalAlignment(HAlign_Center);
	if (!Body.IsEmpty())
	{
		UVerticalBoxSlot* BodySlot = Column->AddChildToVerticalBox(MakeText(WidgetTree, Body, 18, FLinearColor(0.85f, 0.85f, 0.85f), ETextJustify::Center));
		BodySlot->SetHorizontalAlignment(HAlign_Center);
		BodySlot->SetPadding(FMargin(0.f, 16.f, 0.f, 8.f));
	}

	for (const TPair<FText, EZEMenuAction>& Spec : ButtonSpecs)
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>();
		Button->SetBackgroundColor(FLinearColor(0.15f, 0.15f, 0.15f, 0.9f));
		Button->SetContent(MakeText(WidgetTree, Spec.Key, 22, FLinearColor::White, ETextJustify::Center));

		USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
		Size->SetWidthOverride(360.f);
		Size->SetHeightOverride(54.f);
		Size->SetContent(Button);
		UVerticalBoxSlot* ButtonSlot = Column->AddChildToVerticalBox(Size);
		ButtonSlot->SetHorizontalAlignment(HAlign_Center);
		ButtonSlot->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));

		UZEMenuButtonHandler* Handler = NewObject<UZEMenuButtonHandler>(this);
		Handler->Menu = this;
		Handler->Action = Spec.Value;
		Button->OnClicked.AddDynamic(Handler, &UZEMenuButtonHandler::HandleClicked);
		Handlers.Add(Handler);
		Buttons.Add(Button);
	}

	AddToCanvas(Canvas, Column, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);
}

void UZEMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	FocusFirstButton();
}

void UZEMenuWidget::FocusFirstButton()
{
	if (Buttons.Num() > 0 && Buttons[0] != nullptr)
	{
		Buttons[0]->SetKeyboardFocus();
	}
}

void UZEMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// Keyboard/gamepad users need to see which button is selected.
	bool bAnyFocused = false;
	for (UButton* Button : Buttons)
	{
		const bool bFocused = Button->HasKeyboardFocus() || Button->IsHovered();
		bAnyFocused |= Button->HasKeyboardFocus();
		Button->SetBackgroundColor(bFocused ? FLinearColor(0.75f, 0.1f, 0.06f, 1.f) : FLinearColor(0.15f, 0.15f, 0.15f, 0.9f));
	}
	// A click on the background would leave nothing focused: gamepads could no longer navigate.
	if (!bAnyFocused)
	{
		FocusFirstButton();
	}
}

void UZEMenuWidget::HandleAction(EZEMenuAction Action)
{
	UGameFeedback::PlaySound2D(this, EFeedbackSound::UIClick);
	APlayerController* PC = GetOwningPlayer();
	AZombieEscapeGameMode* GameMode = GetWorld()->GetAuthGameMode<AZombieEscapeGameMode>();

	switch (Action)
	{
	case EZEMenuAction::Resume:
		if (AZombieEscapePlayerController* GamePC = Cast<AZombieEscapePlayerController>(PC))
		{
			GamePC->SetGamePausedWithMenu(false);
		}
		break;
	case EZEMenuAction::NewRun:
	{
		const UZombieEscapeGameInstance* GameInstance = GetGameInstance<UZombieEscapeGameInstance>();
		UGameplayStatics::OpenLevel(this, GameInstance ? GameInstance->DungeonMapName : FName(TEXT("/Game/Levels/L_Dungeon")));
		break;
	}
	case EZEMenuAction::Restart:
		if (GameMode != nullptr)
		{
			GameMode->RestartRun();
		}
		break;
	case EZEMenuAction::MainMenu:
		if (GameMode != nullptr)
		{
			GameMode->ReturnToMainMenu();
		}
		break;
	case EZEMenuAction::Quit:
		UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
		break;
	}
}

// ---------------------------------------------------------------------------
// Level transition
// ---------------------------------------------------------------------------

namespace
{
	/** Time for the title text to appear once the screen is black. */
	constexpr float TitleAppearTime = 0.3f;
}

void UZELevelTransitionWidget::Setup(const FText& InHeader, const FText& InTitle, float InFadeOutTime, float InHoldTime, float InFadeInTime)
{
	Header = InHeader;
	Title = InTitle;
	FadeOutTime = FMath::Max(0.f, InFadeOutTime);
	HoldTime = FMath::Max(0.f, InHoldTime);
	FadeInTime = FMath::Max(0.f, InFadeInTime);
	Elapsed = 0.f;
}

TSharedRef<SWidget> UZELevelTransitionWidget::RebuildWidget()
{
	if (WidgetTree == nullptr)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (WidgetTree->RootWidget == nullptr)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UZELevelTransitionWidget::BuildTree()
{
	using namespace ZEUI;
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Canvas;

	Black = MakePanel(WidgetTree, nullptr, FLinearColor::Black, FMargin(0.f));
	AddToCanvas(Canvas, Black, FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D::ZeroVector, FVector2D::ZeroVector)->SetOffsets(FMargin(0.f));

	TitleColumn = WidgetTree->ConstructWidget<UVerticalBox>();
	TitleColumn->AddChildToVerticalBox(MakeText(WidgetTree, Header, 24, FLinearColor(0.75f, 0.75f, 0.75f), ETextJustify::Center))
		->SetHorizontalAlignment(HAlign_Center);
	UVerticalBoxSlot* TitleSlot = TitleColumn->AddChildToVerticalBox(MakeText(WidgetTree, Title, 60, FLinearColor::White, ETextJustify::Center));
	TitleSlot->SetHorizontalAlignment(HAlign_Center);
	TitleSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
	AddToCanvas(Canvas, TitleColumn, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);

	ApplyOpacity();
}

void UZELevelTransitionWidget::ApplyOpacity()
{
	if (Black == nullptr || TitleColumn == nullptr)
	{
		return;
	}
	const float HoldEnd = FadeOutTime + HoldTime;
	float BlackAlpha = 1.f;
	float TextAlpha = 0.f;
	if (Elapsed < FadeOutTime)
	{
		BlackAlpha = Elapsed / FadeOutTime;
	}
	else if (Elapsed < HoldEnd)
	{
		TextAlpha = FMath::Clamp((Elapsed - FadeOutTime) / TitleAppearTime, 0.f, 1.f);
	}
	else
	{
		BlackAlpha = FadeInTime > 0.f ? 1.f - FMath::Clamp((Elapsed - HoldEnd) / FadeInTime, 0.f, 1.f) : 0.f;
		TextAlpha = BlackAlpha;
	}
	Black->SetRenderOpacity(BlackAlpha);
	TitleColumn->SetRenderOpacity(TextAlpha);
}

void UZELevelTransitionWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// Stay in step with the generator's timers, which stop while the game is paused.
	if (const UWorld* World = GetWorld(); World != nullptr && World->IsPaused())
	{
		return;
	}
	Elapsed += InDeltaTime;
	ApplyOpacity();
	if (Elapsed >= FadeOutTime + HoldTime + FadeInTime)
	{
		RemoveFromParent();
	}
}
