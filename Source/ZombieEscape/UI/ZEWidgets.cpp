// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/ZEWidgets.h"
#include "UI/MinimapProjection.h"

#include "Blueprint/WidgetTree.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/Texture2D.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/Image.h"
#include "Brushes/SlateColorBrush.h"
#include "Widgets/Text/STextBlock.h"
#include "Components/OverlaySlot.h"
#include "Components/Overlay.h"
#include "Components/ScaleBox.h"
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
#include "Core/ZEGameUserSettings.h"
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
#include "UI/CharacterPreviewActor.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Weapons/WeaponBase.h"
#include "Weapons/WeaponData.h"
#include "Weapons/WeaponInventoryComponent.h"

namespace
{
	// STYLE.md section 6: dark ink buttons (#22252A) with paper text (#F4EFE6), crimson when focused.
	const FLinearColor OptionButtonColor(0.016f, 0.018f, 0.023f, 0.95f);
	const FLinearColor OptionFocusColor(0.75f, 0.1f, 0.06f, 1.f);
}

namespace ZEUI
{
	// STYLE.md section 6: dark slate HUD backing (#181D27 at 0.85 alpha) with rounded corners.
	const FLinearColor PanelColor(0.0091f, 0.0123f, 0.0203f, 0.85f);
	const FLinearColor PaperText(0.905f, 0.862f, 0.791f);
	constexpr float PanelCornerRadius = 6.f;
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
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.OutlineSettings = FSlateBrushOutlineSettings(PanelCornerRadius);
		Border->SetBrush(Brush);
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

	UImage* MakeIcon(UWidgetTree* Tree, UTexture2D* Texture, float Size)
	{
		UImage* Icon = Tree->ConstructWidget<UImage>();
		if (Texture != nullptr)
		{
			Icon->SetBrushFromTexture(Texture);
		}
		Icon->SetDesiredSizeOverride(FVector2D(Size));
		return Icon;
	}

	/** Icon followed by a widget, vertically centred. */
	UHorizontalBox* MakeIconRow(UWidgetTree* Tree, UTexture2D* Texture, float IconSize, UWidget* Content, float Gap = 8.f)
	{
		UHorizontalBox* Row = Tree->ConstructWidget<UHorizontalBox>();
		UHorizontalBoxSlot* IconSlot = Row->AddChildToHorizontalBox(MakeIcon(Tree, Texture, IconSize));
		IconSlot->SetVerticalAlignment(VAlign_Center);
		if (Content != nullptr)
		{
			UHorizontalBoxSlot* ContentSlot = Row->AddChildToHorizontalBox(Content);
			ContentSlot->SetVerticalAlignment(VAlign_Center);
			ContentSlot->SetPadding(FMargin(Gap, 0.f, 0.f, 0.f));
		}
		return Row;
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

	// Same view as the game camera: turned by its yaw, squashed by its pitch.
	float Yaw = FallbackCameraYaw;
	float Pitch = FallbackCameraPitch;
	if (const AZombieEscapeCharacter* Player = Cast<AZombieEscapeCharacter>(GetOwningPlayerPawn()))
	{
		Yaw = Player->GetCameraYaw();
		Pitch = Player->GetCameraPitch();
	}
	const FMinimapProjection Projection = bMatchCameraView
		? FMinimapProjection::Make(Yaw, FMath::Sin(FMath::DegreesToRadians(FMath::Abs(Pitch))))
		: FMinimapProjection::Make(0.f, 1.f);

	// Fit the discovered rooms: full zoom shows CellsAcross cells; zoom out if they need more, centred on them.
	FVector2f Min(TNumericLimits<float>::Max());
	FVector2f Max(TNumericLimits<float>::Lowest());
	for (const FDungeonRoomData& Room : Gen->GetLayout().Rooms)
	{
		if (Gen->IsRoomDiscovered(Room.Cell))
		{
			const FVector2f P = Projection.ProjectCell(Room.Cell);
			Min = FVector2f(FMath::Min(Min.X, P.X), FMath::Min(Min.Y, P.Y));
			Max = FVector2f(FMath::Max(Max.X, P.X), FMath::Max(Max.Y, P.Y));
		}
	}
	if (Min.X > Max.X)
	{
		Min = Max = FVector2f::ZeroVector;
	}
	const FVector2f RoomHalf = Projection.ProjectedHalfExtent(1.f);
	const FVector2f Span = (Max - Min) + RoomHalf * 2.f;
	const FVector2f Usable = FVector2f(FMath::Max(1.f, Size.X - 2.f * MapPadding), FMath::Max(1.f, Size.Y - 2.f * MapPadding));
	const float Step = FMath::Min3(FMath::Min(Size.X, Size.Y) / CellsAcross, Usable.X / Span.X, Usable.Y / Span.Y);
	const FVector2f Origin = Size * 0.5f - (Min + Max) * 0.5f * Step;
	const float Cell = Step * RoomFill;

	// Every box is drawn square in map space and turned/squashed around its centre by the projection.
	const FSlateRenderTransform MapTransform(FMatrix2x2(Projection.A, Projection.C, Projection.B, Projection.D));
	auto Box = [&](const FVector2f& Center, float Side, const FLinearColor& Color, int32 Layer)
	{
		const FGeometry BoxGeometry = AllottedGeometry.MakeChild(FVector2f(Side), FSlateLayoutTransform(Center - FVector2f(Side * 0.5f)),
			MapTransform, FVector2f(0.5f, 0.5f));
		FSlateDrawElement::MakeBox(OutDrawElements, Layer, BoxGeometry.ToPaintGeometry(), White, ESlateDrawEffect::None,
			Color * InWidgetStyle.GetColorAndOpacityTint());
	};
	auto CellCenter = [&](const FIntPoint& GridCell) { return Origin + Projection.ProjectCell(GridCell) * Step; };

	FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(), White, ESlateDrawEffect::None,
		FLinearColor(0.f, 0.f, 0.f, 0.45f) * InWidgetStyle.GetColorAndOpacityTint());

	for (const FDungeonRoomData& Room : Gen->GetLayout().Rooms)
	{
		if (!Gen->IsRoomDiscovered(Room.Cell))
		{
			continue;
		}
		const FVector2f Center = CellCenter(Room.Cell);
		const bool bVisited = Gen->IsRoomVisited(Room.Cell);

		for (int32 Dir = 0; Dir < DungeonDirection::Count; ++Dir)
		{
			const EDungeonDirection Direction = EDungeonDirection(Dir);
			if (Room.HasDoor(Direction) && Gen->IsRoomDiscovered(Room.Cell + DungeonDirection::ToOffset(Direction)))
			{
				const FIntPoint Offset = DungeonDirection::ToOffset(Direction);
				const FVector2f DoorCenter = Center + Projection.Transform(FVector2f(Offset.Y, -Offset.X)) * (Step * 0.5f);
				Box(DoorCenter, Step * 0.22f, FLinearColor(0.6f, 0.6f, 0.6f, 0.9f), LayerId + 2);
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
			Box(Center, Cell + 4.f, FLinearColor::White, LayerId + 2);
		}
		Box(Center, Cell, Fill, LayerId + 3);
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

UZEGameHUDWidget::UZEGameHUDWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	auto FindIcon = [](const TCHAR* Name) -> UTexture2D*
	{
		const FString Path = FString::Printf(TEXT("/Game/UI/Textures/T_Icon_%s.T_Icon_%s"), Name, Name);
		return ConstructorHelpers::FObjectFinderOptional<UTexture2D>(*Path).Get();
	};
	ReloadIconTexture = FindIcon(TEXT("Reload"));
	HealthIcon = FindIcon(TEXT("Health"));
	CoinIcon = FindIcon(TEXT("Coin"));
	KeyIcon = FindIcon(TEXT("Key"));
	DynamiteIcon = FindIcon(TEXT("Dynamite"));
	AmmoIcon = FindIcon(TEXT("Ammo"));
	WeaponIcon = FindIcon(TEXT("Weapon"));
	BossIcon = FindIcon(TEXT("Boss"));
	LevelIcon = FindIcon(TEXT("Level"));
	ItemIcon = FindIcon(TEXT("Item"));
}

void UZEGameHUDWidget::UpdateReloadIcon(const AZombieEscapeCharacter* Player, float DeltaTime)
{
	if (ReloadIcon == nullptr)
	{
		return;
	}
	const UWeaponInventoryComponent* Inventory = Player ? Player->GetWeaponInventory() : nullptr;
	const AWeaponBase* Weapon = Inventory ? Inventory->GetActiveWeapon() : nullptr;
	FVector2D ScreenPosition;
	const bool bShow = Weapon != nullptr && Weapon->IsReloading() && !Player->IsDead()
		&& UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(GetOwningPlayer(),
			Player->GetActorLocation() + FVector(0.f, 0.f, ReloadIconHeight), ScreenPosition, false);
	if (!bShow)
	{
		ReloadIcon->SetVisibility(ESlateVisibility::Collapsed);
		ReloadIconAngle = 0.f;
		return;
	}
	ReloadIcon->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* IconSlot = Cast<UCanvasPanelSlot>(ReloadIcon->Slot))
	{
		IconSlot->SetPosition(ScreenPosition);
	}
	ReloadIconAngle = FMath::Fmod(ReloadIconAngle + DeltaTime * ReloadIconSpinSpeed * 360.f, 360.f);
	ReloadIcon->SetRenderTransformAngle(ReloadIconAngle);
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

	// Reload icon: follows the player's head on screen (positioned every tick).
	ReloadIcon = WidgetTree->ConstructWidget<UImage>();
	if (ReloadIconTexture != nullptr)
	{
		ReloadIcon->SetBrushFromTexture(ReloadIconTexture);
	}
	ReloadIcon->SetDesiredSizeOverride(FVector2D(ReloadIconSize));
	ReloadIcon->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	ReloadIcon->SetVisibility(ESlateVisibility::Collapsed);
	AddToCanvas(Canvas, ReloadIcon, FAnchors(0.f, 0.f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector, FVector2D(ReloadIconSize));

	// --- Top left: health, weapons, coins, items ---
	UVerticalBox* LeftColumn = WidgetTree->ConstructWidget<UVerticalBox>();

	// Health: heart + bar with the numbers on top of it.
	HealthBar = WidgetTree->ConstructWidget<UProgressBar>();
	HealthBar->SetFillColorAndOpacity(FLinearColor(0.8f, 0.08f, 0.08f));
	HealthText = MakeText(WidgetTree, FText::GetEmpty(), 14, FLinearColor::White, ETextJustify::Center);
	UOverlay* HealthOverlay = WidgetTree->ConstructWidget<UOverlay>();
	UOverlaySlot* HealthBarSlot = HealthOverlay->AddChildToOverlay(HealthBar);
	HealthBarSlot->SetHorizontalAlignment(HAlign_Fill);
	HealthBarSlot->SetVerticalAlignment(VAlign_Fill);
	UOverlaySlot* HealthTextSlot = HealthOverlay->AddChildToOverlay(HealthText);
	HealthTextSlot->SetHorizontalAlignment(HAlign_Center);
	HealthTextSlot->SetVerticalAlignment(VAlign_Center);
	USizeBox* HealthSize = WidgetTree->ConstructWidget<USizeBox>();
	HealthSize->SetWidthOverride(270.f);
	HealthSize->SetHeightOverride(26.f);
	HealthSize->SetContent(HealthOverlay);
	LeftColumn->AddChildToVerticalBox(MakePanel(WidgetTree, MakeIconRow(WidgetTree, HealthIcon, 40.f, HealthSize), PanelColor, FMargin(8.f, 6.f)));

	// Weapons: gun icon + name, then ammo icon + ammo.
	for (int32 SlotIndex = 0; SlotIndex < UWeaponInventoryComponent::NumSlots; ++SlotIndex)
	{
		UTextBlock* Text = MakeText(WidgetTree, FText::GetEmpty(), 15);
		UTextBlock* AmmoText = MakeText(WidgetTree, FText::GetEmpty(), 15);
		UImage* Ammo = MakeIcon(WidgetTree, AmmoIcon, 22.f);
		UHorizontalBox* Row = MakeIconRow(WidgetTree, WeaponIcon, 26.f, Text);
		UHorizontalBoxSlot* AmmoIconSlot = Row->AddChildToHorizontalBox(Ammo);
		AmmoIconSlot->SetVerticalAlignment(VAlign_Center);
		AmmoIconSlot->SetPadding(FMargin(14.f, 0.f, 0.f, 0.f));
		UHorizontalBoxSlot* AmmoTextSlot = Row->AddChildToHorizontalBox(AmmoText);
		AmmoTextSlot->SetVerticalAlignment(VAlign_Center);
		AmmoTextSlot->SetPadding(FMargin(4.f, 0.f, 0.f, 0.f));

		UBorder* Panel = MakePanel(WidgetTree, Row, PanelColor, FMargin(10.f, 4.f));
		UVerticalBoxSlot* BoxSlot = LeftColumn->AddChildToVerticalBox(Panel);
		BoxSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
		WeaponSlots.Add(Panel);
		WeaponTexts.Add(Text);
		WeaponAmmoTexts.Add(AmmoText);
		WeaponAmmoIcons.Add(Ammo);
	}

	// Coins, keys and dynamite side by side.
	CoinsText = MakeText(WidgetTree, FText::GetEmpty(), 20, Gold);
	KeysText = MakeText(WidgetTree, FText::GetEmpty(), 20, FLinearColor(1.f, 0.9f, 0.45f));
	DynamiteText = MakeText(WidgetTree, FText::GetEmpty(), 20, FLinearColor(1.f, 0.55f, 0.45f));
	UHorizontalBox* Resources = WidgetTree->ConstructWidget<UHorizontalBox>();
	const TPair<UTexture2D*, UTextBlock*> ResourceSpecs[] = { { CoinIcon, CoinsText }, { KeyIcon, KeysText }, { DynamiteIcon, DynamiteText } };
	for (const TPair<UTexture2D*, UTextBlock*>& Spec : ResourceSpecs)
	{
		UHorizontalBoxSlot* ResourceSlot = Resources->AddChildToHorizontalBox(
			MakePanel(WidgetTree, MakeIconRow(WidgetTree, Spec.Key, 30.f, Spec.Value, 6.f), PanelColor, FMargin(8.f, 4.f, 12.f, 4.f)));
		ResourceSlot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
	}
	LeftColumn->AddChildToVerticalBox(Resources)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));

	ItemsBox = WidgetTree->ConstructWidget<UWrapBox>();
	ItemsBox->SetInnerSlotPadding(FVector2D(4.f, 4.f));
	USizeBox* ItemsSize = WidgetTree->ConstructWidget<USizeBox>();
	ItemsSize->SetWidthOverride(340.f);
	ItemsSize->SetContent(ItemsBox);
	LeftColumn->AddChildToVerticalBox(ItemsSize)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

	AddToCanvas(Canvas, LeftColumn, FAnchors(0.f, 0.f), FVector2D::ZeroVector, FVector2D(28.f, 28.f));

	// --- Top right: level + minimap ---
	UVerticalBox* RightColumn = WidgetTree->ConstructWidget<UVerticalBox>();
	LevelText = MakeText(WidgetTree, FText::GetEmpty(), 20, FLinearColor::White, ETextJustify::Right);
	RightColumn->AddChildToVerticalBox(MakePanel(WidgetTree, MakeIconRow(WidgetTree, LevelIcon, 30.f, LevelText), PanelColor,
		FMargin(8.f, 4.f, 12.f, 4.f)))->SetHorizontalAlignment(HAlign_Right);
	USizeBox* MapSize = WidgetTree->ConstructWidget<USizeBox>();
	MapSize->SetWidthOverride(250.f);
	MapSize->SetHeightOverride(250.f);
	MapSize->SetContent(WidgetTree->ConstructWidget<UZEMinimapWidget>(UZEMinimapWidget::StaticClass()));
	RightColumn->AddChildToVerticalBox(MapSize)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	AddToCanvas(Canvas, RightColumn, FAnchors(1.f, 0.f), FVector2D(1.f, 0.f), FVector2D(-28.f, 28.f));

	// --- Top centre: boss bar ---
	BossPanel = WidgetTree->ConstructWidget<UVerticalBox>();
	BossName = MakeText(WidgetTree, FText::GetEmpty(), 20, FLinearColor(1.f, 0.85f, 0.8f), ETextJustify::Center);
	BossPanel->AddChildToVerticalBox(MakeIconRow(WidgetTree, BossIcon, 34.f, BossName))->SetHorizontalAlignment(HAlign_Center);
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
		UBorder* Chip = MakePanel(WidgetTree, MakeIconRow(WidgetTree, ItemIcon, 16.f, Text, 4.f), Color, FMargin(4.f, 2.f, 6.f, 2.f));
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
				FString Ammo;
				bool bShowAmmo = false;
				FLinearColor Color(0.5f, 0.5f, 0.5f);
				if (Weapon != nullptr && Weapon->GetWeaponData() != nullptr)
				{
					const FString Reserve = Weapon->HasInfiniteAmmo() ? FString(TEXT("inf.")) : FString::FromInt(Weapon->GetAmmo());
					// Melee weapons (no magazine, infinite) show no ammo at all.
					bShowAmmo = Weapon->UsesMagazine() || !Weapon->HasInfiniteAmmo();
					if (Weapon->IsReloading())
					{
						Ammo = FString::Printf(TEXT("RECARGANDO %d%%"), FMath::RoundToInt(Weapon->GetReloadProgress() * 100.f));
					}
					else if (Weapon->UsesMagazine())
					{
						// Loaded shots | reserve.
						Ammo = FString::Printf(TEXT("%d | %s"), Weapon->GetMagazineAmmo(), *Reserve);
					}
					else
					{
						Ammo = Weapon->HasInfiniteAmmo() ? Reserve : FString::Printf(TEXT("%d / %d"), Weapon->GetAmmo(), Weapon->GetMaxAmmo());
					}
					Label = FText::FromString(FString::Printf(TEXT("%d  %s"), SlotIndex + 1, *Weapon->GetWeaponData()->DisplayName.ToString()));
					if (!Weapon->HasAmmo())
					{
						Color = FLinearColor(1.f, 0.35f, 0.25f);
					}
					else if (Weapon->IsReloading() || !Weapon->HasLoadedShot())
					{
						Color = FLinearColor(1.f, 0.8f, 0.3f);
					}
					else
					{
						Color = FLinearColor::White;
					}
				}
				WeaponTexts[SlotIndex]->SetText(Label);
				WeaponTexts[SlotIndex]->SetColorAndOpacity(FSlateColor(Color));
				WeaponAmmoTexts[SlotIndex]->SetText(FText::FromString(Ammo));
				WeaponAmmoTexts[SlotIndex]->SetColorAndOpacity(FSlateColor(Color));
				const ESlateVisibility AmmoVisibility = bShowAmmo ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
				WeaponAmmoTexts[SlotIndex]->SetVisibility(AmmoVisibility);
				WeaponAmmoIcons[SlotIndex]->SetVisibility(AmmoVisibility);
				FLinearColor SlotColor = PanelColor;
				if (bActive)
				{
					SlotColor = Weapon->GetWeaponData()->Color * 0.45f;
					SlotColor.A = 0.85f;
				}
				WeaponSlots[SlotIndex]->SetBrushColor(SlotColor);
			}
		}

		CoinsText->SetText(FText::AsNumber(Player->GetCoins()));
		KeysText->SetText(FText::AsNumber(Player->GetKeys()));
		DynamiteText->SetText(FText::Format(NSLOCTEXT("HUD", "Dynamite", "{0} [Q]"), FText::AsNumber(Player->GetDynamite())));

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
	UpdateReloadIcon(Cast<AZombieEscapeCharacter>(GetOwningPlayerPawn()), InDeltaTime);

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

	if (BackgroundImage != nullptr)
	{
		// Picture at its own aspect ratio, scaled to cover the whole screen (edges cropped as needed).
		UImage* Picture = WidgetTree->ConstructWidget<UImage>();
		Picture->SetBrushFromTexture(BackgroundImage, true);
		UScaleBox* Cover = WidgetTree->ConstructWidget<UScaleBox>();
		Cover->SetStretch(EStretch::ScaleToFill);
		Cover->SetContent(Picture);
		AddToCanvas(Canvas, Cover, FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D::ZeroVector, FVector2D::ZeroVector)->SetOffsets(FMargin(0.f));
	}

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
		Button->SetBackgroundColor(OptionButtonColor);
		Button->SetContent(MakeText(WidgetTree, Spec.Key, 22, PaperText, ETextJustify::Center));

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
		Button->SetBackgroundColor(bFocused ? OptionFocusColor : OptionButtonColor);
	}
	// A click on the background would leave nothing focused: gamepads could no longer navigate.
	// Not while the options screen is on top: it owns the focus then.
	if (!bAnyFocused && OptionsScreen == nullptr)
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
	case EZEMenuAction::Options:
		OpenOptions();
		break;
	case EZEMenuAction::ChooseCharacter:
		OpenCharacterSelect();
		break;
	case EZEMenuAction::Quit:
		UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
		break;
	}
}

void UZEMenuWidget::OpenOptions()
{
	if (OptionsScreen == nullptr)
	{
		UZEOptionsWidget* Options = CreateWidget<UZEOptionsWidget>(GetOwningPlayer(), UZEOptionsWidget::StaticClass());
		if (Options != nullptr)
		{
			Options->SetParentMenu(this);
			OpenSubScreen(Options);
		}
	}
}

void UZEMenuWidget::OpenCharacterSelect()
{
	if (OptionsScreen == nullptr)
	{
		UZECharacterSelectWidget* Select = CreateWidget<UZECharacterSelectWidget>(GetOwningPlayer(), UZECharacterSelectWidget::StaticClass());
		if (Select != nullptr)
		{
			Select->SetParentMenu(this);
			OpenSubScreen(Select);
		}
	}
}

void UZEMenuWidget::OpenSubScreen(UUserWidget* Screen)
{
	OptionsScreen = Screen;
	SetVisibility(ESlateVisibility::Collapsed);
	// Above every other menu (pause 10, end screen 20).
	Screen->AddToViewport(30);
}

void UZEMenuWidget::OnOptionsClosed()
{
	OptionsScreen = nullptr;
	SetVisibility(ESlateVisibility::Visible);
	FocusFirstButton();
}

void UZEMenuWidget::NativeDestruct()
{
	// The pause key can close the pause menu while the options are open: close them too.
	if (OptionsScreen != nullptr)
	{
		if (UZEOptionsWidget* Options = Cast<UZEOptionsWidget>(OptionsScreen))
		{
			Options->SetParentMenu(nullptr);
		}
		if (UZECharacterSelectWidget* Select = Cast<UZECharacterSelectWidget>(OptionsScreen))
		{
			Select->SetParentMenu(nullptr);
		}
		OptionsScreen->RemoveFromParent();
		OptionsScreen = nullptr;
	}
	Super::NativeDestruct();
}

// ---------------------------------------------------------------------------
// Character selection
// ---------------------------------------------------------------------------

void UZECharacterSelectButtonHandler::HandleClicked()
{
	if (Screen != nullptr)
	{
		Screen->HandleAction(Action);
	}
}

UZECharacterSelectWidget::UZECharacterSelectWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ModelNames = { NSLOCTEXT("Character", "Male", "Explorador"), NSLOCTEXT("Character", "Female", "Exploradora") };
	static ConstructorHelpers::FObjectFinder<UTexture2D> MaleIcon(TEXT("/Game/UI/Textures/T_Icon_Male.T_Icon_Male"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> FemaleIcon(TEXT("/Game/UI/Textures/T_Icon_Female.T_Icon_Female"));
	ModelIcons = { MaleIcon.Object, FemaleIcon.Object };
}

int32 UZECharacterSelectWidget::GetModelCount() const
{
	return GetDefault<AZombieEscapeCharacter>()->GetPlayerModels().Num();
}

TSharedRef<SWidget> UZECharacterSelectWidget::RebuildWidget()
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

UButton* UZECharacterSelectWidget::MakeButton(const FText& Label, EZECharacterSelectAction Action, float Width, float Height, int32 FontSize)
{
	using namespace ZEUI;
	UButton* Button = WidgetTree->ConstructWidget<UButton>();
	Button->SetBackgroundColor(OptionButtonColor);
	Button->SetContent(MakeText(WidgetTree, Label, FontSize, FLinearColor::White, ETextJustify::Center));
	UZECharacterSelectButtonHandler* Handler = NewObject<UZECharacterSelectButtonHandler>(this);
	Handler->Screen = this;
	Handler->Action = Action;
	Button->OnClicked.AddDynamic(Handler, &UZECharacterSelectButtonHandler::HandleClicked);
	Handlers.Add(Handler);
	Buttons.Add(Button);
	return Button;
}

void UZECharacterSelectWidget::BuildTree()
{
	using namespace ZEUI;
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Canvas;

	UTextBlock* Title = MakeText(WidgetTree, NSLOCTEXT("Character", "Title", "ELIGE PERSONAJE"), 48, Accent, ETextJustify::Center);
	AddToCanvas(Canvas, Title, FAnchors(0.5f, 0.f), FVector2D(0.5f, 0.f), FVector2D(0.f, 40.f));

	auto Sized = [this](UWidget* Content, float Width, float Height)
	{
		USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
		Size->SetWidthOverride(Width);
		Size->SetHeightOverride(Height);
		Size->SetContent(Content);
		return Size;
	};

	// Bottom: < [icon name] >, then start / back.
	UVerticalBox* Bottom = WidgetTree->ConstructWidget<UVerticalBox>();
	UHorizontalBox* Picker = WidgetTree->ConstructWidget<UHorizontalBox>();
	Picker->AddChildToHorizontalBox(Sized(MakeButton(FText::FromString(TEXT("<")), EZECharacterSelectAction::Previous, 64.f, 56.f, 26), 64.f, 56.f))
		->SetVerticalAlignment(VAlign_Center);
	NameText = MakeText(WidgetTree, FText::GetEmpty(), 28, FLinearColor::White);
	NameIcon = MakeIcon(WidgetTree, nullptr, 40.f);
	UHorizontalBox* Name = WidgetTree->ConstructWidget<UHorizontalBox>();
	Name->AddChildToHorizontalBox(NameIcon)->SetVerticalAlignment(VAlign_Center);
	UHorizontalBoxSlot* NameTextSlot = Name->AddChildToHorizontalBox(NameText);
	NameTextSlot->SetVerticalAlignment(VAlign_Center);
	NameTextSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	UBorder* NamePanel = MakePanel(WidgetTree, Name, PanelColor, FMargin(16.f, 6.f));
	NamePanel->SetHorizontalAlignment(HAlign_Center);
	NamePanel->SetVerticalAlignment(VAlign_Center);
	UHorizontalBoxSlot* NameSlot = Picker->AddChildToHorizontalBox(Sized(NamePanel, 320.f, 56.f));
	NameSlot->SetPadding(FMargin(12.f, 0.f));
	NameSlot->SetVerticalAlignment(VAlign_Center);
	Picker->AddChildToHorizontalBox(Sized(MakeButton(FText::FromString(TEXT(">")), EZECharacterSelectAction::Next, 64.f, 56.f, 26), 64.f, 56.f))
		->SetVerticalAlignment(VAlign_Center);
	Bottom->AddChildToVerticalBox(Picker)->SetHorizontalAlignment(HAlign_Center);

	UHorizontalBox* Actions = WidgetTree->ConstructWidget<UHorizontalBox>();
	Actions->AddChildToHorizontalBox(Sized(MakeButton(NSLOCTEXT("Character", "Start", "Comenzar"), EZECharacterSelectAction::Start, 240.f, 54.f, 22), 240.f, 54.f))
		->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
	Actions->AddChildToHorizontalBox(Sized(MakeButton(NSLOCTEXT("Character", "Back", "Volver"), EZECharacterSelectAction::Back, 240.f, 54.f, 22), 240.f, 54.f));
	UVerticalBoxSlot* ActionsSlot = Bottom->AddChildToVerticalBox(Actions);
	ActionsSlot->SetHorizontalAlignment(HAlign_Center);
	ActionsSlot->SetPadding(FMargin(0.f, 16.f, 0.f, 0.f));

	UTextBlock* Hint = MakeText(WidgetTree, NSLOCTEXT("Character", "Hint", "Flechas izquierda / derecha para cambiar de personaje"), 14,
		FLinearColor(0.75f, 0.75f, 0.75f), ETextJustify::Center);
	UVerticalBoxSlot* HintSlot = Bottom->AddChildToVerticalBox(Hint);
	HintSlot->SetHorizontalAlignment(HAlign_Center);
	HintSlot->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));

	AddToCanvas(Canvas, Bottom, FAnchors(0.5f, 1.f), FVector2D(0.5f, 1.f), FVector2D(0.f, -40.f));
}

void UZECharacterSelectWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (const UZombieEscapeGameInstance* GameInstance = GetGameInstance<UZombieEscapeGameInstance>())
	{
		Selection = FMath::Max(0, GameInstance->SelectedPlayerModel);
	}
	APlayerController* PC = GetOwningPlayer();
	if (Stage == nullptr && PC != nullptr)
	{
		Stage = GetWorld()->SpawnActor<ACharacterPreviewActor>(StageLocation, FRotator::ZeroRotator);
		if (Stage != nullptr)
		{
			PC->SetViewTarget(Stage);
		}
	}
	ShowSelection();
	// Focus "Comenzar" (buttons: <, >, Comenzar, Volver).
	if (Buttons.IsValidIndex(2))
	{
		Buttons[2]->SetKeyboardFocus();
	}
}

void UZECharacterSelectWidget::NativeDestruct()
{
	if (Stage != nullptr)
	{
		if (APlayerController* PC = GetOwningPlayer())
		{
			PC->SetViewTarget(PC);
		}
		Stage->Destroy();
		Stage = nullptr;
	}
	Super::NativeDestruct();
}

void UZECharacterSelectWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	bool bAnyFocused = false;
	for (UButton* Button : Buttons)
	{
		const bool bFocused = Button->HasKeyboardFocus() || Button->IsHovered();
		bAnyFocused |= Button->HasKeyboardFocus();
		Button->SetBackgroundColor(bFocused ? OptionFocusColor : OptionButtonColor);
	}
	if (!bAnyFocused && Buttons.IsValidIndex(2))
	{
		Buttons[2]->SetKeyboardFocus();
	}
}

FReply UZECharacterSelectWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	// Left / right always switch the character (they would otherwise move the focus between the buttons).
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Left || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_LeftStick_Left || Key == EKeys::A)
	{
		HandleAction(EZECharacterSelectAction::Previous);
		return FReply::Handled();
	}
	if (Key == EKeys::Right || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_LeftStick_Right || Key == EKeys::D)
	{
		HandleAction(EZECharacterSelectAction::Next);
		return FReply::Handled();
	}
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
	{
		HandleAction(EZECharacterSelectAction::Back);
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

void UZECharacterSelectWidget::ShowSelection()
{
	const TArray<FPlayerModel>& Models = GetDefault<AZombieEscapeCharacter>()->GetPlayerModels();
	if (Models.Num() == 0)
	{
		return;
	}
	Selection = (Selection % Models.Num() + Models.Num()) % Models.Num();
	if (Stage != nullptr)
	{
		Stage->ShowModel(Models[Selection]);
	}
	if (NameText != nullptr)
	{
		NameText->SetText(ModelNames.IsValidIndex(Selection) ? ModelNames[Selection] : FText::AsNumber(Selection + 1));
	}
	if (NameIcon != nullptr && ModelIcons.IsValidIndex(Selection) && ModelIcons[Selection] != nullptr)
	{
		NameIcon->SetBrushFromTexture(ModelIcons[Selection]);
	}
}

void UZECharacterSelectWidget::HandleAction(EZECharacterSelectAction Action)
{
	UGameFeedback::PlaySound2D(this, EFeedbackSound::UIClick);
	switch (Action)
	{
	case EZECharacterSelectAction::Previous:
		--Selection;
		ShowSelection();
		break;
	case EZECharacterSelectAction::Next:
		++Selection;
		ShowSelection();
		break;
	case EZECharacterSelectAction::Start:
	{
		UZombieEscapeGameInstance* GameInstance = GetGameInstance<UZombieEscapeGameInstance>();
		if (GameInstance != nullptr)
		{
			GameInstance->SelectedPlayerModel = Selection;
		}
		UGameplayStatics::OpenLevel(this, GameInstance ? GameInstance->DungeonMapName : FName(TEXT("/Game/Levels/L_Dungeon")));
		break;
	}
	case EZECharacterSelectAction::Back:
		Close();
		break;
	}
}

void UZECharacterSelectWidget::Close()
{
	UZEMenuWidget* Parent = ParentMenu.Get();
	ParentMenu = nullptr;
	RemoveFromParent();
	if (Parent != nullptr)
	{
		Parent->OnOptionsClosed();
	}
}

// ---------------------------------------------------------------------------
// Options
// ---------------------------------------------------------------------------

namespace
{

	FText VolumeText(float Volume)
	{
		return FText::FromString(FString::Printf(TEXT("%d %%"), FMath::RoundToInt(FMath::Clamp(Volume, 0.f, 1.f) * 100.f)));
	}

	FText WindowModeText(EWindowMode::Type Mode)
	{
		switch (Mode)
		{
		case EWindowMode::Fullscreen:         return NSLOCTEXT("Options", "Fullscreen", "Pantalla completa");
		case EWindowMode::WindowedFullscreen: return NSLOCTEXT("Options", "Borderless", "Ventana sin bordes");
		default:                              return NSLOCTEXT("Options", "Windowed", "Ventana");
		}
	}

	const EWindowMode::Type WindowModes[] = { EWindowMode::Fullscreen, EWindowMode::WindowedFullscreen, EWindowMode::Windowed };
}

void UZEOptionButtonHandler::HandleClicked()
{
	if (Options != nullptr)
	{
		Options->ChangeOption(Option, Step);
	}
}

TSharedRef<SWidget> UZEOptionsWidget::RebuildWidget()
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

UButton* UZEOptionsWidget::MakeButton(const FText& Label, EZEOption Option, int32 Step)
{
	using namespace ZEUI;
	UButton* Button = WidgetTree->ConstructWidget<UButton>();
	Button->SetBackgroundColor(OptionButtonColor);
	Button->SetContent(MakeText(WidgetTree, Label, 22, FLinearColor::White, ETextJustify::Center));

	UZEOptionButtonHandler* Handler = NewObject<UZEOptionButtonHandler>(this);
	Handler->Options = this;
	Handler->Option = Option;
	Handler->Step = Step;
	Button->OnClicked.AddDynamic(Handler, &UZEOptionButtonHandler::HandleClicked);
	Handlers.Add(Handler);
	Buttons.Add(Button);
	return Button;
}

void UZEOptionsWidget::AddRow(UVerticalBox* Column, const FText& Label, EZEOption Option)
{
	using namespace ZEUI;
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();

	auto AddFixed = [this, Row](UWidget* Content, float Width)
	{
		USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
		Size->SetWidthOverride(Width);
		Size->SetHeightOverride(48.f);
		Size->SetContent(Content);
		UHorizontalBoxSlot* BoxSlot = Row->AddChildToHorizontalBox(Size);
		BoxSlot->SetVerticalAlignment(VAlign_Center);
		BoxSlot->SetPadding(FMargin(6.f, 0.f));
	};

	UTextBlock* LabelText = MakeText(WidgetTree, Label, 22, FLinearColor(0.85f, 0.85f, 0.85f));
	AddFixed(LabelText, 260.f);
	AddFixed(MakeButton(FText::FromString(TEXT("<")), Option, -1), 56.f);
	UTextBlock* Value = MakeText(WidgetTree, FText::GetEmpty(), 22, FLinearColor::White, ETextJustify::Center);
	ValueTexts.Add(Option, Value);
	AddFixed(Value, 280.f);
	AddFixed(MakeButton(FText::FromString(TEXT(">")), Option, 1), 56.f);

	UVerticalBoxSlot* RowSlot = Column->AddChildToVerticalBox(Row);
	RowSlot->SetHorizontalAlignment(HAlign_Center);
	RowSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
}

UZEComboBoxString::UZEComboBoxString()
{
	FSlateFontInfo MenuFont = FCoreStyle::GetDefaultFontStyle("Regular", 20);
	InitFont(MenuFont);
	InitForegroundColor(FSlateColor(FLinearColor::White));

	// Dark rows, red when hovered or selected, like the menu buttons.
	FTableRowStyle Rows = GetItemStyle();
	const FSlateColorBrush RowBrush(FLinearColor(0.1f, 0.1f, 0.1f, 1.f));
	const FSlateColorBrush HoverBrush(FLinearColor(0.75f, 0.1f, 0.06f, 1.f));
	const FSlateColorBrush SelectedBrush(FLinearColor(0.4f, 0.06f, 0.04f, 1.f));
	Rows.SetEvenRowBackgroundBrush(RowBrush);
	Rows.SetOddRowBackgroundBrush(RowBrush);
	Rows.SetEvenRowBackgroundHoveredBrush(HoverBrush);
	Rows.SetOddRowBackgroundHoveredBrush(HoverBrush);
	Rows.SetActiveBrush(SelectedBrush);
	Rows.SetInactiveBrush(SelectedBrush);
	Rows.SetActiveHoveredBrush(HoverBrush);
	Rows.SetInactiveHoveredBrush(HoverBrush);
	Rows.SetTextColor(FSlateColor(FLinearColor::White));
	Rows.SetSelectedTextColor(FSlateColor(FLinearColor::White));
	SetItemStyle(Rows);
}

TSharedRef<SWidget> UZEComboBoxString::HandleGenerateWidget(TSharedPtr<FString> Item) const
{
	return SNew(STextBlock)
		.Text(FText::FromString(Item.IsValid() ? *Item : FString()))
		.Font(GetFont())
		.ColorAndOpacity(FSlateColor(FLinearColor::White));
}

FString UZEOptionsWidget::ResolutionLabel(const FIntPoint& Resolution)
{
	return FString::Printf(TEXT("%d x %d"), Resolution.X, Resolution.Y);
}

void UZEOptionsWidget::AddResolutionRow(UVerticalBox* Column, const FText& Label)
{
	using namespace ZEUI;
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	auto AddFixed = [this, Row](UWidget* Content, float Width)
	{
		USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
		Size->SetWidthOverride(Width);
		Size->SetHeightOverride(48.f);
		Size->SetContent(Content);
		UHorizontalBoxSlot* BoxSlot = Row->AddChildToHorizontalBox(Size);
		BoxSlot->SetVerticalAlignment(VAlign_Center);
		BoxSlot->SetPadding(FMargin(6.f, 0.f));
	};
	AddFixed(MakeText(WidgetTree, Label, 22, FLinearColor(0.85f, 0.85f, 0.85f)), 260.f);

	// Same width as "<" + value + ">" of the other rows (56 + 280 + 56 plus their padding).
	ResolutionCombo = WidgetTree->ConstructWidget<UZEComboBoxString>();
	for (const FIntPoint& Resolution : GetResolutions())
	{
		ResolutionCombo->AddOption(ResolutionLabel(Resolution));
	}
	ResolutionCombo->SetMaxListHeight(360.f);
	ResolutionCombo->OnSelectionChanged.AddDynamic(this, &UZEOptionsWidget::HandleResolutionSelected);
	AddFixed(ResolutionCombo, 416.f);

	UVerticalBoxSlot* RowSlot = Column->AddChildToVerticalBox(Row);
	RowSlot->SetHorizontalAlignment(HAlign_Center);
	RowSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
}

void UZEOptionsWidget::HandleResolutionSelected(FString SelectedItem, ESelectInfo::Type SelectionType)
{
	if (bUpdatingCombo || SelectionType == ESelectInfo::Direct)
	{
		return;
	}
	UZEGameUserSettings* Settings = UZEGameUserSettings::Get();
	if (Settings == nullptr || Settings->GetFullscreenMode() == EWindowMode::WindowedFullscreen)
	{
		return;
	}
	for (const FIntPoint& Resolution : GetResolutions())
	{
		if (ResolutionLabel(Resolution) == SelectedItem)
		{
			UGameFeedback::PlaySound2D(this, EFeedbackSound::UIClick);
			Settings->SetScreenResolution(Resolution);
			Settings->ApplyResolutionSettings(false);
			Settings->SaveSettings();
			break;
		}
	}
	RefreshValues();
}

void UZEOptionsWidget::BuildTree()
{
	using namespace ZEUI;
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Canvas;

	UBorder* Background = MakePanel(WidgetTree, nullptr, FLinearColor(0.02f, 0.01f, 0.01f, 0.92f), FMargin(0.f));
	AddToCanvas(Canvas, Background, FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D::ZeroVector, FVector2D::ZeroVector)->SetOffsets(FMargin(0.f));

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	UVerticalBoxSlot* TitleSlot = Column->AddChildToVerticalBox(
		MakeText(WidgetTree, NSLOCTEXT("Options", "Title", "OPCIONES"), 54, FLinearColor::White, ETextJustify::Center));
	TitleSlot->SetHorizontalAlignment(HAlign_Center);
	TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 16.f));

	AddRow(Column, NSLOCTEXT("Options", "Master", "Volumen general"), EZEOption::MasterVolume);
	AddRow(Column, NSLOCTEXT("Options", "Music", "Musica"), EZEOption::MusicVolume);
	AddRow(Column, NSLOCTEXT("Options", "Effects", "Efectos"), EZEOption::EffectsVolume);
	AddResolutionRow(Column, NSLOCTEXT("Options", "Resolution", "Resolucion"));
	AddRow(Column, NSLOCTEXT("Options", "WindowMode", "Modo de pantalla"), EZEOption::WindowMode);

	USizeBox* BackSize = WidgetTree->ConstructWidget<USizeBox>();
	BackSize->SetWidthOverride(360.f);
	BackSize->SetHeightOverride(54.f);
	BackSize->SetContent(MakeButton(NSLOCTEXT("Options", "Back", "Volver"), EZEOption::Back, 0));
	UVerticalBoxSlot* BackSlot = Column->AddChildToVerticalBox(BackSize);
	BackSlot->SetHorizontalAlignment(HAlign_Center);
	BackSlot->SetPadding(FMargin(0.f, 28.f, 0.f, 0.f));

	AddToCanvas(Canvas, Column, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);
	RefreshValues();
}

void UZEOptionsWidget::NativeConstruct()
{
	Super::NativeConstruct();
	FocusFirstButton();
}

void UZEOptionsWidget::FocusFirstButton()
{
	// The right arrow of the first row: keyboard and gamepad start on a volume control.
	const int32 Index = Buttons.Num() > 1 ? 1 : 0;
	if (Buttons.IsValidIndex(Index) && Buttons[Index] != nullptr)
	{
		Buttons[Index]->SetKeyboardFocus();
	}
}

void UZEOptionsWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	bool bAnyFocused = false;
	for (UButton* Button : Buttons)
	{
		const bool bFocused = Button->HasKeyboardFocus() || Button->IsHovered();
		bAnyFocused |= Button->HasKeyboardFocus();
		Button->SetBackgroundColor(bFocused ? OptionFocusColor : OptionButtonColor);
	}
	// The resolution list (closed or open) also counts as focused.
	if (ResolutionCombo != nullptr && (ResolutionCombo->HasAnyUserFocus() || ResolutionCombo->HasFocusedDescendants() || ResolutionCombo->IsOpen()))
	{
		bAnyFocused = true;
	}
	if (!bAnyFocused)
	{
		FocusFirstButton();
	}
}

TArray<FIntPoint> UZEOptionsWidget::GetResolutions() const
{
	TArray<FIntPoint> Found;
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(Found);
	if (Found.Num() == 0)
	{
		UKismetSystemLibrary::GetConvenientWindowedResolutions(Found);
	}

	TArray<FIntPoint> Resolutions;
	for (const FIntPoint& Resolution : Found)
	{
		Resolutions.AddUnique(Resolution);
	}
	if (const UZEGameUserSettings* Settings = UZEGameUserSettings::Get())
	{
		Resolutions.AddUnique(Settings->GetScreenResolution());
	}
	Resolutions.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
	return Resolutions;
}

void UZEOptionsWidget::ChangeOption(EZEOption Option, int32 Step)
{
	UGameFeedback::PlaySound2D(this, EFeedbackSound::UIClick);
	if (Option == EZEOption::Back)
	{
		Close();
		return;
	}

	UZEGameUserSettings* Settings = UZEGameUserSettings::Get();
	if (Settings == nullptr)
	{
		return;
	}

	auto StepVolume = [this, Step](float& Volume)
	{
		Volume = FMath::Clamp(FMath::RoundToFloat((Volume + Step * VolumeStep) * 100.f) / 100.f, 0.f, 1.f);
	};

	switch (Option)
	{
	case EZEOption::MasterVolume:
		StepVolume(Settings->MasterVolume);
		break;
	case EZEOption::MusicVolume:
		StepVolume(Settings->MusicVolume);
		break;
	case EZEOption::EffectsVolume:
		StepVolume(Settings->EffectsVolume);
		break;
	case EZEOption::WindowMode:
	{
		const int32 Count = int32(UE_ARRAY_COUNT(WindowModes));
		int32 Current = 0;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			if (WindowModes[Index] == Settings->GetFullscreenMode())
			{
				Current = Index;
			}
		}
		const EWindowMode::Type Mode = WindowModes[(Current + Step + Count) % Count];
		Settings->SetFullscreenMode(Mode);
		if (Mode == EWindowMode::WindowedFullscreen)
		{
			Settings->SetScreenResolution(Settings->GetDesktopResolution());
		}
		Settings->ApplyResolutionSettings(false);
		break;
	}
	default:
		break;
	}

	Settings->ApplyAudio(this);
	Settings->SaveSettings();
	RefreshValues();
}

void UZEOptionsWidget::RefreshValues()
{
	const UZEGameUserSettings* Settings = UZEGameUserSettings::Get();
	auto SetValue = [this](EZEOption Option, const FText& Text)
	{
		if (const TObjectPtr<UTextBlock>* Found = ValueTexts.Find(Option))
		{
			(*Found)->SetText(Text);
		}
	};
	if (Settings == nullptr)
	{
		return;
	}
	SetValue(EZEOption::MasterVolume, VolumeText(Settings->MasterVolume));
	SetValue(EZEOption::MusicVolume, VolumeText(Settings->MusicVolume));
	SetValue(EZEOption::EffectsVolume, VolumeText(Settings->EffectsVolume));
	const FIntPoint Resolution = Settings->GetFullscreenMode() == EWindowMode::WindowedFullscreen
		? Settings->GetDesktopResolution() : Settings->GetScreenResolution();
	FText ResolutionText = FText::FromString(FString::Printf(TEXT("%d x %d"), Resolution.X, Resolution.Y));
	if (Settings->GetFullscreenMode() == EWindowMode::WindowedFullscreen)
	{
		ResolutionText = FText::Format(NSLOCTEXT("Options", "DesktopResolution", "{0} (escritorio)"), ResolutionText);
	}
	if (ResolutionCombo != nullptr)
	{
		// Borderless always uses the desktop resolution: show it and lock the list.
		const FString Label = ResolutionLabel(Resolution);
		bUpdatingCombo = true;
		if (ResolutionCombo->FindOptionIndex(Label) == INDEX_NONE)
		{
			ResolutionCombo->AddOption(Label);
		}
		ResolutionCombo->SetSelectedOption(Label);
		bUpdatingCombo = false;
		ResolutionCombo->SetIsEnabled(Settings->GetFullscreenMode() != EWindowMode::WindowedFullscreen);
		ResolutionCombo->SetToolTipText(Settings->GetFullscreenMode() == EWindowMode::WindowedFullscreen ? ResolutionText : FText::GetEmpty());
	}
	SetValue(EZEOption::WindowMode, WindowModeText(Settings->GetFullscreenMode()));
}

void UZEOptionsWidget::Close()
{
	UZEMenuWidget* Parent = ParentMenu.Get();
	ParentMenu = nullptr;
	RemoveFromParent();
	if (Parent != nullptr)
	{
		Parent->OnOptionsClosed();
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
