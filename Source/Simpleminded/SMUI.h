// Copyright (c) 2026 Coeurnix. MIT License.
// All game UI, written in Slate (no UMG assets needed).
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Styling/SlateBrush.h"
#include "SMTypes.h"
#include "SMUI.generated.h"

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

/**
 * A cinematic: an HTML/SVG animation in Content/Cinematics/<Name>/index.html (shown in a web view)
 * plus an optional mixed soundtrack /Game/Audio/Cinematics/<Name>_Mix. Contract: SourceArt/Cinematics/WEB_CINEMATICS.md.
 */
UCLASS()
class SIMPLEMINDED_API USMCinematic : public UObject
{
	GENERATED_BODY()
public:
	void Play(UObject* WorldContext, const FString& Name, float FallbackSeconds);
	/** Starts the clock and the soundtrack (once the page has loaded). */
	void Start();
	void Stop();
	void MarkEnded() { bEnded = true; }
	bool HasPage() const { return !PageUrl.IsEmpty(); }
	bool IsStarted() const { return bStarted; }
	const FString& GetUrl() const { return PageUrl; }
	bool IsFinished() const;
	float GetTime() const;

	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> Audio;

private:
	FString PageUrl;
	float Fallback = 10.f;
	bool bStarted = false;
	bool bEnded = false;
	double StartTime = 0.0;
};

/** Full-screen cinematic (web view) with subtitle track and "hold to skip". */
class SSMCinematicOverlay : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSMCinematicOverlay) {}
		SLATE_ARGUMENT(USMCinematic*, Movie)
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
	TWeakObjectPtr<USMCinematic> Movie;
	TSharedPtr<class SWebBrowser> Browser;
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
	TSharedRef<SWidget> MakeButton(TAttribute<FText> Label, FOnClicked OnClick, TAttribute<FSlateColor> Color, int32 FontSize = 22, TAttribute<bool> Enabled = true);
	TSharedRef<SWidget> MakeSidePanels();
	FText ChatHint() const;
	FText CameraTip() const;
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
	TSharedPtr<SVerticalBox> NoticeBox;
	TSharedPtr<SEditableTextBox> Chat;
	/** A spoken line (revealed word by word over RevealSeconds) or a notice; Age counts up. */
	struct FLine { FSMSubtitle S; float Age = 0.f; float Life = 6.f; };
	TArray<TSharedRef<FLine>> Subtitles;
	TArray<TSharedRef<FLine>> Notices;
	int32 LastNoticeCount = 0;
	int32 TipStage = -1;
	float TipAge = 99.f;
	bool bCameraTipShown = false;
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
	bool bModelRowsBuilt = false;
	FString MicTranscript;
	bool bMicTesting = false;
	bool bHeardSpeaker = false;
	float Glow = 0.f;
	bool bPendingStart = false;
	bool bRestart = false;
};
