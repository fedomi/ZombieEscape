// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ZEWidgets.generated.h"

class ADungeonGenerator;
class UBorder;
class UButton;
class UCanvasPanel;
class UProgressBar;
class UTextBlock;
class UVerticalBox;
class UWrapBox;
class UZEMenuWidget;

/**
 * UMG interface of Last Descent. Widgets build their tree in C++ (RebuildWidget), so no WBP asset is
 * required; a designer can still subclass them in Blueprint for styling later.
 */

/** Minimap: rooms of the current level drawn with Slate boxes (visited, discovered, current, special). */
UCLASS()
class ZOMBIEESCAPE_API UZEMinimapWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	TWeakObjectPtr<ADungeonGenerator> Generator;
};

/** In-game HUD: health, weapons and ammo, coins, passive items, level, minimap, boss bar, prompts, damage flash. */
UCLASS()
class ZOMBIEESCAPE_API UZEGameHUDWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildTree();
	void RefreshItems(const class UPlayerStatsComponent* Stats);

	UPROPERTY(Transient) TObjectPtr<UProgressBar> HealthBar;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HealthText;
	UPROPERTY(Transient) TArray<TObjectPtr<UBorder>> WeaponSlots;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> WeaponTexts;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CoinsText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> KeysText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DynamiteText;
	UPROPERTY(Transient) TObjectPtr<UWrapBox> ItemsBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LevelText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PromptText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PromptDescription;
	/** Semi-transparent background behind the prompt and the item description; hidden while there is no prompt. */
	UPROPERTY(Transient) TObjectPtr<UBorder> PromptPanel;

	UPROPERTY(EditDefaultsOnly, Category = "HUD")
	FLinearColor PromptBackgroundColor = FLinearColor(0.f, 0.f, 0.f, 0.6f);
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> BossPanel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> BossName;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> BossBar;
	UPROPERTY(Transient) TObjectPtr<UBorder> DamageFlash;

	TWeakObjectPtr<ADungeonGenerator> Generator;
	float LastHealth = -1.f;
	float FlashAlpha = 0.f;
	int32 ShownItemCount = -1;
};

UENUM()
enum class EZEMenuAction : uint8
{
	Resume,
	NewRun,
	Restart,
	MainMenu,
	Quit
};

/** Receives one button's click and forwards it with its action (dynamic delegates can't capture). */
UCLASS()
class ZOMBIEESCAPE_API UZEMenuButtonHandler : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY() TObjectPtr<UZEMenuWidget> Menu;
	EZEMenuAction Action = EZEMenuAction::Resume;

	UFUNCTION()
	void HandleClicked();
};

/** Full-screen menu: title, body text and a vertical list of buttons (mouse, keyboard and gamepad). */
UCLASS()
class ZOMBIEESCAPE_API UZEMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Fills the menu. Call before adding it to the viewport. */
	void Setup(const FText& InTitle, const FText& InBody, const FLinearColor& InTitleColor,
		const TArray<TPair<FText, EZEMenuAction>>& InButtons, float InBackgroundOpacity = 0.75f);

	void HandleAction(EZEMenuAction Action);

	/** Gives keyboard/gamepad focus to the first button. */
	void FocusFirstButton();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildTree();

	FText Title;
	FText Body;
	FLinearColor TitleColor = FLinearColor::White;
	TArray<TPair<FText, EZEMenuAction>> ButtonSpecs;
	float BackgroundOpacity = 0.75f;

	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> Buttons;
	UPROPERTY(Transient) TArray<TObjectPtr<UZEMenuButtonHandler>> Handlers;
};

/**
 * Transition between levels: the screen fades to black, the next level's title appears (a small header such
 * as "Nivel 2" and the name), then everything fades back in and the widget removes itself.
 */
UCLASS()
class ZOMBIEESCAPE_API UZELevelTransitionWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Fills the transition. Call before adding it to the viewport; the timeline starts when it is shown. */
	void Setup(const FText& InHeader, const FText& InTitle, float InFadeOutTime, float InHoldTime, float InFadeInTime);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildTree();
	void ApplyOpacity();

	FText Header;
	FText Title;
	float FadeOutTime = 0.6f;
	float HoldTime = 2.f;
	float FadeInTime = 0.6f;
	float Elapsed = 0.f;

	UPROPERTY(Transient) TObjectPtr<UBorder> Black;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> TitleColumn;
};