// Copyright (c) 2026 Coeurnix. MIT License.
// All game UI, written in Slate (no UMG assets needed).
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Styling/SlateBrush.h"
#include "SMTypes.h"
#include "SMUI.generated.h"

class UMediaPlayer;
class UMediaTexture;
class UFileMediaSource;
class UMediaSoundComponent;
class ASMPlayerController;
class ASMMenuController;
class ASMFactoryGameMode;
class UTexture2D;
class SEditableTextBox;
class SVerticalBox;
class UTryllVoiceInputComponent;

/** Latest mic-test transcript on the main menu. */
extern FString GSMMenuTranscript;

namespace SMUI
{
	enum class EFont : uint8 { Title, Mono, Body, BodyBold, Condensed };
	FSlateFontInfo Font(EFont Which, int32 Size);
	const FSlateBrush* WhiteBrush();
	const FSlateBrush* ImageBrush(const FString& TexturePath, FVector2D Size);
	FString FormatClock(float Seconds);
	FLinearColor Ember();
	FLinearColor Bone();
}

/** Plays an mp4 from Content/Movies into a texture + 2D sound. */
UCLASS()
class SIMPLEMINDED_API USMMovie : public UObject
{
	GENERATED_BODY()
public:
	bool Play(AActor* SoundOwner, const FString& FileName, bool bLoop = false);
	void Stop();
	bool IsPlaying() const;
	bool IsFinished() const;
	float GetTime() const;
	float GetDuration() const;
	FSlateBrush& GetBrush() { return Brush; }

	UPROPERTY(Transient) TObjectPtr<UMediaPlayer> Player;
	UPROPERTY(Transient) TObjectPtr<UMediaTexture> Texture;
	UPROPERTY(Transient) TObjectPtr<UFileMediaSource> Source;
	UPROPERTY(Transient) TObjectPtr<UMediaSoundComponent> Sound;

private:
	UFUNCTION() void HandleEnd();
	FSlateBrush Brush;
	bool bEnded = false;
	bool bOpened = false;
	double StartTime = 0.0;
};

/** Full-screen movie with subtitles track and "hold to skip". */
class SSMMovieOverlay : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSMMovieOverlay) {}
		SLATE_ARGUMENT(USMMovie*, Movie)
		SLATE_ARGUMENT(TArray<FSMSubtitle>, Lines)      // shown in order...
		SLATE_ARGUMENT(TArray<float>, LineTimes)        // ...at these times (seconds)
		SLATE_EVENT(FSimpleDelegate, OnFinished)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& G, const double Time, const float Dt) override;
	virtual FReply OnKeyDown(const FGeometry& G, const FKeyEvent& E) override;
	virtual FReply OnKeyUp(const FGeometry& G, const FKeyEvent& E) override;
	virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override;
	virtual FReply OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E) override;
	virtual bool SupportsKeyboardFocus() const override { return true; }

private:
	void Finish();
	TWeakObjectPtr<USMMovie> Movie;
	TArray<FSMSubtitle> Lines;
	TArray<float> LineTimes;
	FSimpleDelegate OnFinished;
	FText CurrentLine;
	FSlateColor CurrentColor;
	float SkipHeld = 0.f;
	bool bSkipDown = false;
	bool bDone = false;
	float Elapsed = 0.f;
	float FadeIn = 0.f;
};

/** The CCTV security-booth HUD. */
class SSMHud : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSMHud) {}
		SLATE_ARGUMENT(ASMPlayerController*, Owner)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& G, const double Time, const float Dt) override;
	void AddSubtitle(const FSMSubtitle& S);
	void FocusChat();
	bool IsChatFocused() const;

private:
	ASMFactoryGameMode* GM() const;
	TSharedRef<SWidget> MakeCameraButtons();
	TSharedRef<SWidget> MakeButton(const FText& Label, FOnClicked OnClick, TAttribute<FSlateColor> Color, int32 FontSize = 22, TAttribute<bool> Enabled = true);
	FText CamLabel() const;
	FText TimeStamp() const;
	FText Countdown() const;
	FSlateColor CountdownColor() const;
	FText CallLabel() const;
	FSlateColor CallColor() const;
	FText TalkLabel() const;
	FText StatusText() const;
	EVisibility RecVisibility() const;

	TWeakObjectPtr<ASMPlayerController> Owner;
	TSharedPtr<SVerticalBox> SubtitleBox;
	TSharedPtr<SEditableTextBox> Chat;
	TArray<TPair<FSMSubtitle, float>> Subtitles;
	FDelegateHandle SubHandle;
	double Clock = 0.0;
	int32 LastCount = 0;
};

class SSMPauseMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSMPauseMenu) {}
		SLATE_ARGUMENT(ASMPlayerController*, Owner)
	SLATE_END_ARGS()
	void Construct(const FArguments& InArgs);
private:
	TWeakObjectPtr<ASMPlayerController> Owner;
};

/** Main menu with the mic/speaker/model check screen. */
class SSMMainMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSMMainMenu) {}
		SLATE_ARGUMENT(ASMMenuController*, Owner)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& G, const double Time, const float Dt) override;
	void ShowPage(int32 Page);
	bool HandleBack();

private:
	TSharedRef<SWidget> MakeMenuPage();
	TSharedRef<SWidget> MakeSetupPage();
	TSharedRef<SWidget> MakeCreditsPage();
	TSharedRef<SWidget> MakeRestartPage();
	TSharedRef<SWidget> MenuButton(const FText& Label, FOnClicked OnClick, TAttribute<bool> Enabled = true);
	void BeginMicTest();
	void EndMicTest();

	TWeakObjectPtr<ASMMenuController> Owner;
	TSharedPtr<class SWidgetSwitcher> Switcher;
	TSharedPtr<SVerticalBox> ModelList;
	FString MicTranscript;
	bool bMicTesting = false;
	bool bHeardSpeaker = false;
	float Glow = 0.f;
	bool bPendingStart = false;
	bool bRestart = false;
};
