// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/ComboBoxString.h"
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
class UZEOptionsWidget;

/**
 * UMG interface of Last Descent. Widgets build their tree in C++ (RebuildWidget), so no WBP asset is
 * required; a designer can still subclass them in Blueprint for styling later.
 */

/**
 * Minimap: rooms of the current level drawn with Slate boxes (visited, discovered, current, special).
 * Drawn with the game camera's view: turned by its yaw and squashed by its pitch, so "up" on the map is "up" on screen.
 */
UCLASS()
class ZOMBIEESCAPE_API UZEMinimapWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Turn and tilt the map like the player's camera. Off: flat top-down map with grid north up. */
	UPROPERTY(EditDefaultsOnly, Category = "Minimap")
	bool bMatchCameraView = true;

	/** Camera yaw and pitch used when there is no player character to read them from. */
	UPROPERTY(EditDefaultsOnly, Category = "Minimap")
	float FallbackCameraYaw = 45.f;

	UPROPERTY(EditDefaultsOnly, Category = "Minimap", meta = (ClampMin = "-89", ClampMax = "0"))
	float FallbackCameraPitch = -40.f;

	/** Grid cells that fit across the widget at full zoom; the map zooms out when the discovered rooms need more room. */
	UPROPERTY(EditDefaultsOnly, Category = "Minimap", meta = (ClampMin = "3"))
	float CellsAcross = 5.f;

	/** Part of a grid cell covered by its room box (the rest is the gap between rooms). */
	UPROPERTY(EditDefaultsOnly, Category = "Minimap", meta = (ClampMin = "0.3", ClampMax = "1"))
	float RoomFill = 0.8f;

	/** Empty border, in pixels, kept around the rooms. */
	UPROPERTY(EditDefaultsOnly, Category = "Minimap", meta = (ClampMin = "0"))
	float MapPadding = 10.f;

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

public:
	UZEGameHUDWidget(const FObjectInitializer& ObjectInitializer);

protected:
	/** Spinning icon shown over the player's head while the active weapon reloads (Tools/Python/setup_ui_textures.py). */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Reload")
	TObjectPtr<class UTexture2D> ReloadIconTexture;

	// HUD icons, baked from the POLYGON Icons pack (BakeHudIcons + Tools/Textures/finish_ui_icons.py).
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Icons") TObjectPtr<class UTexture2D> HealthIcon;
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Icons") TObjectPtr<class UTexture2D> CoinIcon;
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Icons") TObjectPtr<class UTexture2D> KeyIcon;
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Icons") TObjectPtr<class UTexture2D> DynamiteIcon;
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Icons") TObjectPtr<class UTexture2D> AmmoIcon;
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Icons") TObjectPtr<class UTexture2D> WeaponIcon;
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Icons") TObjectPtr<class UTexture2D> BossIcon;
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Icons") TObjectPtr<class UTexture2D> LevelIcon;
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Icons") TObjectPtr<class UTexture2D> ItemIcon;

	UPROPERTY(EditDefaultsOnly, Category = "HUD|Reload", meta = (ClampMin = "8"))
	float ReloadIconSize = 44.f;

	/** Height above the player's origin (capsule centre) where the icon is drawn, in cm. */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Reload")
	float ReloadIconHeight = 150.f;

	/** Turns per second of the icon. */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Reload")
	float ReloadIconSpinSpeed = 1.25f;

	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildTree();
	void RefreshItems(const class UPlayerStatsComponent* Stats);
	void UpdateReloadIcon(const class AZombieEscapeCharacter* Player, float DeltaTime);

	UPROPERTY(Transient) TObjectPtr<class UImage> ReloadIcon;
	float ReloadIconAngle = 0.f;

	UPROPERTY(Transient) TObjectPtr<UProgressBar> HealthBar;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HealthText;
	UPROPERTY(Transient) TArray<TObjectPtr<UBorder>> WeaponSlots;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> WeaponTexts;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> WeaponAmmoTexts;
	UPROPERTY(Transient) TArray<TObjectPtr<class UImage>> WeaponAmmoIcons;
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
	Options,
	/** Opens the character selection screen, which starts the run. */
	ChooseCharacter,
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

	/** Full-screen picture behind the menu (cropped to fill), darkened by the background colour. Call before showing it. */
	void SetBackgroundImage(class UTexture2D* InImage) { BackgroundImage = InImage; }

	void HandleAction(EZEMenuAction Action);

	/** Gives keyboard/gamepad focus to the first button. */
	void FocusFirstButton();

	/** Hides this menu behind the options screen. */
	void OpenOptions();

	/** Hides this menu behind the character selection screen. */
	void OpenCharacterSelect();

	/** Called by a sub-screen (options, character selection) when it closes: shows this menu again. */
	void OnOptionsClosed();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildTree();

	/** Shows Screen on top and hides this menu. */
	void OpenSubScreen(UUserWidget* Screen);

	/** Options or character screen opened from this menu (closed with it, e.g. when the pause key resumes the game). */
	UPROPERTY(Transient) TObjectPtr<UUserWidget> OptionsScreen;

	FText Title;
	FText Body;
	FLinearColor TitleColor = FLinearColor::White;
	TArray<TPair<FText, EZEMenuAction>> ButtonSpecs;
	float BackgroundOpacity = 0.75f;

	UPROPERTY(Transient) TObjectPtr<class UTexture2D> BackgroundImage;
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
UENUM()
enum class EZEOption : uint8
{
	MasterVolume,
	MusicVolume,
	EffectsVolume,
	Resolution,
	WindowMode,
	Back
};

/** Receives a click on one arrow of the options screen and forwards the option and the step (-1, +1). */
UCLASS()
class ZOMBIEESCAPE_API UZEOptionButtonHandler : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY() TObjectPtr<UZEOptionsWidget> Options;
	EZEOption Option = EZEOption::Back;
	int32 Step = 0;

	UFUNCTION()
	void HandleClicked();
};

/** Combo box with the menu's font and colours (they can only be set before the Slate widget is built). */
UCLASS()
class ZOMBIEESCAPE_API UZEComboBoxString : public UComboBoxString
{
	GENERATED_BODY()

public:
	UZEComboBoxString();

protected:
	/** White text with the menu font for the selected value and every row of the list (the default is black). */
	virtual TSharedRef<SWidget> HandleGenerateWidget(TSharedPtr<FString> Item) const override;
};

/**
 * Options screen (main menu and pause menu): master, music and effects volume, screen resolution and window mode.
 * Every change applies at once and is saved in GameUserSettings.ini (UZEGameUserSettings).
 */
UCLASS()
class ZOMBIEESCAPE_API UZEOptionsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Menu to show again when the screen closes. */
	void SetParentMenu(UZEMenuWidget* InParent) { ParentMenu = InParent; }

	/** Changes Option by Step (volume +-10 %, next/previous window mode); Back closes the screen. */
	void ChangeOption(EZEOption Option, int32 Step);

	void FocusFirstButton();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Volume change per click (0-1). */
	UPROPERTY(EditDefaultsOnly, Category = "Options", meta = (ClampMin = "0.01", ClampMax = "0.5"))
	float VolumeStep = 0.1f;

private:
	UFUNCTION()
	void HandleResolutionSelected(FString SelectedItem, ESelectInfo::Type SelectionType);

	void BuildTree();
	void AddRow(class UVerticalBox* Column, const FText& Label, EZEOption Option);
	/** Resolution row: a drop-down list of the supported resolutions instead of arrows. */
	void AddResolutionRow(class UVerticalBox* Column, const FText& Label);
	static FString ResolutionLabel(const FIntPoint& Resolution);
	UButton* MakeButton(const FText& Label, EZEOption Option, int32 Step);
	void RefreshValues();
	void Close();

	/** Resolutions offered (supported full-screen modes, smallest first), including the current one. */
	TArray<FIntPoint> GetResolutions() const;

	TWeakObjectPtr<UZEMenuWidget> ParentMenu;

	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> Buttons;
	UPROPERTY(Transient) TArray<TObjectPtr<UZEOptionButtonHandler>> Handlers;
	UPROPERTY(Transient) TMap<EZEOption, TObjectPtr<UTextBlock>> ValueTexts;
	UPROPERTY(Transient) TObjectPtr<UZEComboBoxString> ResolutionCombo;

	/** Set while the widget itself changes the combo selection (not the player). */
	bool bUpdatingCombo = false;
};

UENUM()
enum class EZECharacterSelectAction : uint8
{
	Previous,
	Next,
	Start,
	Back
};

UCLASS()
class ZOMBIEESCAPE_API UZECharacterSelectButtonHandler : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY() TObjectPtr<class UZECharacterSelectWidget> Screen;
	EZECharacterSelectAction Action = EZECharacterSelectAction::Back;

	UFUNCTION()
	void HandleClicked();
};

/**
 * Character selection before a run: the selected model turns slowly in the middle of the screen (3D stage,
 * ACharacterPreviewActor), the left/right arrow keys (or the on-screen arrows, d-pad) switch between the male and
 * female explorer, "Comenzar" starts the run with it.
 */
UCLASS()
class ZOMBIEESCAPE_API UZECharacterSelectWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UZECharacterSelectWidget(const FObjectInitializer& ObjectInitializer);

	void SetParentMenu(UZEMenuWidget* InParent) { ParentMenu = InParent; }
	void HandleAction(EZECharacterSelectAction Action);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	/** Name shown under each model (index = the character's PlayerModels). */
	UPROPERTY(EditDefaultsOnly, Category = "Character")
	TArray<FText> ModelNames;

	/** Icon shown next to each name (gender symbols of the POLYGON Icons pack). */
	UPROPERTY(EditDefaultsOnly, Category = "Character")
	TArray<TObjectPtr<class UTexture2D>> ModelIcons;

	/** Where the 3D stage is spawned: far away from the menu map's own content. */
	UPROPERTY(EditDefaultsOnly, Category = "Character")
	FVector StageLocation = FVector(0.f, 0.f, 10000.f);

private:
	void BuildTree();
	UButton* MakeButton(const FText& Label, EZECharacterSelectAction Action, float Width, float Height, int32 FontSize);
	void ShowSelection();
	void Close();
	int32 GetModelCount() const;

	TWeakObjectPtr<UZEMenuWidget> ParentMenu;
	int32 Selection = 0;

	UPROPERTY(Transient) TObjectPtr<class ACharacterPreviewActor> Stage;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(Transient) TObjectPtr<class UImage> NameIcon;
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> Buttons;
	UPROPERTY(Transient) TArray<TObjectPtr<UZECharacterSelectButtonHandler>> Handlers;
};
