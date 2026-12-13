// Copyright (c) 2026 Coeurnix. MIT License.

#include "SMUI.h"
#include "SMPlayerController.h"
#include "SMFactoryGameMode.h"
#include "SMGameInstance.h"
#include "SMInteractable.h"
#include "FudCharacter.h"
#include "Fonts/CompositeFont.h"
#include "Engine/Texture2D.h"
#include "Misc/Paths.h"
#include "SWebBrowser.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SHyperlink.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformProcess.h"
#include "TryllVoiceInputComponent.h"

#define LOCTEXT_NAMESPACE "Simpleminded"

// ── Helpers ───────────────────────────────────────────────────────────────────

FLinearColor SMUI::Ember() { return FLinearColor(1.f, 0.27f, 0.12f); }
FLinearColor SMUI::Bone() { return FLinearColor(0.93f, 0.89f, 0.80f); }

FSlateFontInfo SMUI::Font(EFont Which, int32 Size)
{
	// Free OFL fonts shipped as raw files in Content/Fonts (staged as non-asset files).
	static TMap<int32, TSharedPtr<const FCompositeFont>> Cache;
	const TCHAR* File = nullptr;
	switch (Which)
	{
	case EFont::Title: File = TEXT("Creepster-Regular.ttf"); break;
	case EFont::Mono: File = TEXT("VT323-Regular.ttf"); break;
	case EFont::Body: File = TEXT("Barlow-Regular.ttf"); break;
	case EFont::BodyBold: File = TEXT("Barlow-Bold.ttf"); break;
	case EFont::Condensed: File = TEXT("BarlowCondensed-Medium.ttf"); break;
	}
	TSharedPtr<const FCompositeFont>& Entry = Cache.FindOrAdd((int32)Which);
	if (!Entry.IsValid())
	{
		const FString Path = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Fonts"), File);
		if (FPaths::FileExists(Path))
		{
			Entry = MakeShared<FStandaloneCompositeFont>(FName(File), Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		}
	}
	if (Entry.IsValid()) return FSlateFontInfo(Entry, Size);
	return FCoreStyle::GetDefaultFontStyle(Which == EFont::BodyBold ? "Bold" : "Regular", Size);
}

const FSlateBrush* SMUI::WhiteBrush()
{
	return FCoreStyle::Get().GetBrush("GenericWhiteBox");
}

const FSlateBrush* SMUI::ImageBrush(const FString& TexturePath, FVector2D Size)
{
	static TMap<FString, TSharedPtr<FSlateBrush>> Brushes;
	if (TSharedPtr<FSlateBrush>* Found = Brushes.Find(TexturePath)) return Found->Get();
	TSharedPtr<FSlateBrush> B = MakeShared<FSlateBrush>();
	if (UTexture2D* T = LoadObject<UTexture2D>(nullptr, *TexturePath))
	{
		T->AddToRoot();
		B->SetResourceObject(T);
		B->ImageSize = Size.IsZero() ? FVector2D(T->GetSizeX(), T->GetSizeY()) : Size;
	}
	else
	{
		B->TintColor = FLinearColor::Transparent;
	}
	B->DrawAs = ESlateBrushDrawType::Image;
	Brushes.Add(TexturePath, B);
	return B.Get();
}

FString SMUI::FormatClock(float Seconds)
{
	const int32 S = FMath::Max(0, FMath::CeilToInt(Seconds));
	return FString::Printf(TEXT("%02d:%02d"), S / 60, S % 60);
}

// ── Cinematics ────────────────────────────────────────────────────────────────

void USMCinematic::Play(UObject* WorldContext, const FString& Name, float FallbackSeconds)
{
	Fallback = FallbackSeconds;
	bStarted = bEnded = false;
	const FString Page = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Cinematics"), Name, TEXT("index.html")));
	PageUrl.Reset();
	if (FPaths::FileExists(Page))
	{
		FString P = Page.Replace(TEXT("\\"), TEXT("/")).Replace(TEXT(" "), TEXT("%20"));
		PageUrl = FString(TEXT("file:///")) + P;
	}
	else
	{
		UE_LOG(LogSimpleminded, Log, TEXT("Cinematic page not found (showing captions only): %s"), *Page);
	}
	const FString SoundPath = FString::Printf(TEXT("/Game/Audio/Cinematics/%s_Mix.%s_Mix"), *Name, *Name);
	if (USoundBase* Mix = FPackageName::DoesPackageExist(FString::Printf(TEXT("/Game/Audio/Cinematics/%s_Mix"), *Name)) ? LoadObject<USoundBase>(nullptr, *SoundPath) : nullptr)
	{
		Audio = UGameplayStatics::CreateSound2D(WorldContext, Mix, 1.f, 1.f, 0.f, nullptr, false, false);
		if (Audio) Audio->bIsUISound = true;
	}
}

void USMCinematic::Start()
{
	if (bStarted) return;
	bStarted = true;
	StartTime = FPlatformTime::Seconds();
	if (Audio) Audio->Play();
}

void USMCinematic::Stop()
{
	if (Audio) Audio->Stop();
	bEnded = true;
}

float USMCinematic::GetTime() const { return bStarted ? float(FPlatformTime::Seconds() - StartTime) : 0.f; }

bool USMCinematic::IsFinished() const
{
	if (bEnded) return true;
	if (!bStarted) return false;
	const float T = GetTime();
	if (Audio && Audio->Sound) return T > 1.f && !Audio->IsPlaying();
	return T >= Fallback;
}

void SSMCinematicOverlay::Construct(const FArguments& InArgs)
{
	Movie = InArgs._Movie;
	Lines = InArgs._Lines;
	LineTimes = InArgs._LineTimes;
	OnFinished = InArgs._OnFinished;
	CurrentColor = FSlateColor(FLinearColor::White);

	TSharedRef<SWidget> Picture = SNullWidget::NullWidget;
	if (Movie.IsValid() && Movie->HasPage())
	{
		TWeakObjectPtr<USMCinematic> WeakMovie = Movie;
		Picture = SNew(SBox).Visibility(EVisibility::HitTestInvisible)
		[
			SAssignNew(Browser, SWebBrowser)
			.InitialURL(Movie->GetUrl())
			.ShowControls(false)
			.ShowAddressBar(false)
			.ShowErrorMessage(false)
			.ShowInitialThrobber(false)
			.SupportsTransparency(false)
			.BackgroundColor(FColor::Black)
			.BrowserFrameRate(60)
			.OnLoadCompleted_Lambda([this, WeakMovie]()
			{
				if (!WeakMovie.IsValid() || WeakMovie->IsStarted()) return;
				WeakMovie->Start();
				if (Browser.IsValid()) Browser->ExecuteJavascript(TEXT("window.smStart && window.smStart();"));
			})
			.OnLoadError_Lambda([WeakMovie]() { if (WeakMovie.IsValid()) WeakMovie->Start(); })
			.OnTitleChanged_Lambda([WeakMovie](const FText& Title)
			{
				if (WeakMovie.IsValid() && Title.ToString().Equals(TEXT("sm:done"), ESearchCase::IgnoreCase)) WeakMovie->MarkEnded();
			})
		];
	}
	else if (Movie.IsValid())
	{
		Movie->Start();
	}

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SImage).Image(SMUI::WhiteBrush()).ColorAndOpacity(FLinearColor::Black)
		]
		+ SOverlay::Slot()
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("NoBorder")).Padding(0)
			.ColorAndOpacity_Lambda([this]() { return FLinearColor(1, 1, 1, FMath::Clamp(FadeIn, 0.f, 1.f)); })
			[ Picture ]
		]
		+ SOverlay::Slot().VAlign(VAlign_Bottom).HAlign(HAlign_Center).Padding(FMargin(80, 0, 80, 70))
		[
			SNew(SBorder).BorderImage(SMUI::WhiteBrush()).Padding(FMargin(20, 8))
			.BorderBackgroundColor(FLinearColor(0.005f, 0.004f, 0.003f, 0.84f))
			.Visibility_Lambda([this]() { return CurrentLine.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
			[
			SNew(STextBlock)
			.Text_Lambda([this]() { return CurrentLine; })
			.ColorAndOpacity_Lambda([this]() { return CurrentColor; })
			.Font(SMUI::Font(SMUI::EFont::Body, 26))
			.ShadowOffset(FVector2D(2, 2))
			.ShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.9f))
			.Justification(ETextJustify::Center)
			.AutoWrapText(true)
			]
		]
		+ SOverlay::Slot().VAlign(VAlign_Bottom).HAlign(HAlign_Right).Padding(30)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock)
				.Text(LOCTEXT("HoldSkip", "Hold SPACE to skip"))
				.Font(SMUI::Font(SMUI::EFont::Condensed, 16))
				.ColorAndOpacity(FLinearColor(1, 1, 1, 0.45f))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)
			[
				SNew(SBox).HeightOverride(3).WidthOverride(150)
				[
					SNew(SProgressBar)
					.Percent_Lambda([this]() { return TOptional<float>(SkipHeld / 1.f); })
					.FillColorAndOpacity(SMUI::Ember())
				]
			]
		]
	];
}

void SSMCinematicOverlay::Tick(const FGeometry& G, const double Time, const float Dt)
{
	SCompoundWidget::Tick(G, Time, Dt);
	if (bDone) return;
	Elapsed += Dt;
	// A page that never reports loading still plays its soundtrack and captions.
	if (Movie.IsValid() && !Movie->IsStarted() && Elapsed > 8.f) Movie->Start();
	if (Movie.IsValid() && Movie->IsStarted()) FadeIn = FMath::Min(1.f, FadeIn + Dt * 1.5f);
	SkipHeld = bSkipDown ? SkipHeld + Dt : FMath::Max(0.f, SkipHeld - Dt * 2.f);
	const float T = Movie.IsValid() ? Movie->GetTime() : Elapsed;
	int32 Idx = INDEX_NONE;
	for (int32 i = 0; i < LineTimes.Num() && i < Lines.Num(); ++i) if (T >= LineTimes[i]) Idx = i;
	if (Idx != INDEX_NONE)
	{
		const FSMSubtitle& L = Lines[Idx];
		CurrentLine = FText::FromString(L.Text);
		CurrentColor = FSlateColor(L.Color);
	}
	if (SkipHeld >= 1.f || !Movie.IsValid() || (Movie->IsFinished() && Elapsed > 1.f))
	{
		Finish();
	}
}

void SSMCinematicOverlay::Finish()
{
	if (bDone) return;
	bDone = true;
	if (Movie.IsValid()) Movie->Stop();
	OnFinished.ExecuteIfBound();
}

FReply SSMCinematicOverlay::OnKeyDown(const FGeometry& G, const FKeyEvent& E)
{
	if (E.GetKey() == EKeys::SpaceBar || E.GetKey() == EKeys::Escape || E.GetKey() == EKeys::Enter) { bSkipDown = true; return FReply::Handled(); }
	return FReply::Handled();
}
FReply SSMCinematicOverlay::OnKeyUp(const FGeometry& G, const FKeyEvent& E) { bSkipDown = false; return FReply::Handled(); }
FReply SSMCinematicOverlay::OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) { bSkipDown = true; return FReply::Handled(); }
FReply SSMCinematicOverlay::OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E) { bSkipDown = false; return FReply::Handled(); }

// ── CCTV HUD ──────────────────────────────────────────────────────────────────

namespace
{
	TSharedRef<SWidget> Shadowed(const TAttribute<FText>& Text, const FSlateFontInfo& Font, const TAttribute<FSlateColor>& Color)
	{
		return SNew(STextBlock).Text(Text).Font(Font).ColorAndOpacity(Color)
			.ShadowOffset(FVector2D(2, 2)).ShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.85f));
	}

	const FSlateBrush* PanelBrush()
	{
		static FSlateBrush B = []()
		{
			FSlateBrush X = *SMUI::WhiteBrush();
			X.TintColor = FLinearColor(1, 1, 1, 1);
			return X;
		}();
		return &B;
	}
}

ASMFactoryGameMode* SSMHud::GM() const
{
	return Owner.IsValid() ? Owner->GetWorld()->GetAuthGameMode<ASMFactoryGameMode>() : nullptr;
}

TSharedRef<SWidget> SSMHud::MakeButton(TAttribute<FText> Label, FOnClicked OnClick, TAttribute<FSlateColor> Color, int32 FontSize, TAttribute<bool> Enabled)
{
	return SNew(SButton)
		.ButtonColorAndOpacity(Color)
		.ContentPadding(FMargin(18, 8))
		.HAlign(HAlign_Center).VAlign(VAlign_Center)
		.OnClicked(OnClick)
		.IsEnabled(Enabled)
		.IsFocusable(false)
		[
			SNew(STextBlock).Text(Label).Font(SMUI::Font(SMUI::EFont::Mono, FontSize)).ColorAndOpacity(FLinearColor(0.95f, 0.95f, 0.9f))
		];
}

TSharedRef<SWidget> SSMHud::MakeCameraButtons()
{
	TSharedRef<SHorizontalBox> Box = SNew(SHorizontalBox);
	for (int32 i = 0; i < 3; ++i)
	{
		Box->AddSlot().AutoWidth().Padding(3, 0)
		[
			SNew(SBox).Visibility_Lambda([this, i]() { ASMFactoryGameMode* G = GM(); return G && G->GetStageCameras().IsValidIndex(i) ? EVisibility::Visible : EVisibility::Collapsed; })
			[
				SNew(SButton)
				.ButtonColorAndOpacity_Lambda([this, i]() { ASMFactoryGameMode* G = GM(); return FSlateColor(G && G->GetActiveCameraIndex() == i ? FLinearColor(0.25f, 0.55f, 0.3f) : FLinearColor(0.16f, 0.16f, 0.16f)); })
				.ContentPadding(FMargin(16, 8))
				.HAlign(HAlign_Center).VAlign(VAlign_Center)
				.IsFocusable(false)
				.OnClicked_Lambda([this, i]() { if (ASMFactoryGameMode* G = GM()) G->SelectCamera(i); return FReply::Handled(); })
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(STextBlock).Text(FText::Format(LOCTEXT("CamN", "CAM {0}"), i + 1)).Font(SMUI::Font(SMUI::EFont::Mono, 20)).ColorAndOpacity(FLinearColor(0.95f, 0.95f, 0.9f))
					]
					// A green dot marks every camera that can see Fud right now.
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0, 0, 0)
					[
						SNew(SBox).WidthOverride(12).HeightOverride(12)
						[
							SNew(SImage).Image(FCoreStyle::Get().GetBrush("Icons.FilledCircle"))
							.ColorAndOpacity_Lambda([this, i]() { ASMFactoryGameMode* G = GM(); return FSlateColor(G && G->IsFudVisibleOn(i) ? FLinearColor(0.2f, 1.f, 0.3f) : FLinearColor(0.f, 0.f, 0.f, 0.f)); })
						]
					]
				]
			]
		];
	}
	return Box;
}

void SSMHud::Construct(const FArguments& InArgs)
{
	Owner = InArgs._Owner;
	if (ASMFactoryGameMode* G = GM())
	{
		SubHandle = G->OnSubtitle.AddSP(this, &SSMHud::AddSubtitle);
	}
	const FLinearColor Phosphor(0.88f, 0.95f, 0.88f);

	ChildSlot
	[
		SNew(SOverlay)
		// Top-left: camera + timestamp.
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(48, 36)
		[
			SNew(SVerticalBox).Visibility(EVisibility::HitTestInvisible)
			+ SVerticalBox::Slot().AutoHeight()[ Shadowed(MakeAttributeSP(this, &SSMHud::CamLabel), SMUI::Font(SMUI::EFont::Mono, 40), Phosphor) ]
			+ SVerticalBox::Slot().AutoHeight()[ Shadowed(MakeAttributeSP(this, &SSMHud::TimeStamp), SMUI::Font(SMUI::EFont::Mono, 30), Phosphor) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)
			[
				Shadowed(TAttribute<FText>::CreateLambda([this]() { ASMFactoryGameMode* G = GM(); return FText::FromString(G ? G->GetObjectiveText() : FString()); }),
					SMUI::Font(SMUI::EFont::Condensed, 22), FLinearColor(1.f, 0.85f, 0.5f))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)
				[
				Shadowed(TAttribute<FText>::CreateLambda([this]()
					{
						ASMFactoryGameMode* G = GM();
						if (!G) return FText::GetEmpty();
						if (G->IsGrubbInside()) return FText::FromString(FMath::Fmod(Clock, 1.0) < 0.6 ? TEXT("GRUBB IS IN THE ROOM") : TEXT(""));
						const float T = G->GetPatrolCountdown();
						return T < 0.f ? FText::GetEmpty() : FText::FromString(FString::Printf(TEXT("GRUBB'S ROUNDS IN %s"), *SMUI::FormatClock(T)));
					}),
					SMUI::Font(SMUI::EFont::Mono, 28), FLinearColor(1.f, 0.3f, 0.2f))
				]
			]
			// Top-center: notices (what happened, not who said what).
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(FMargin(480, 40, 480, 0))
			[
				SAssignNew(NoticeBox, SVerticalBox).Visibility(EVisibility::HitTestInvisible)
			]
			// Left: the Overseer's hint card, when a hint is replayed.
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(FMargin(48, 0, 0, 60))
			[
				MakeSidePanels()
			]
			// Above the camera buttons: how the cameras work, and where Fud is.
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(FMargin(26, 0, 0, 98))
			[
				SNew(SBox).Visibility(EVisibility::HitTestInvisible)
				[
					Shadowed(MakeAttributeSP(this, &SSMHud::CameraTip), SMUI::Font(SMUI::EFont::Condensed, 19), FLinearColor(0.55f, 1.f, 0.6f))
				]
			]
		// Top-right: REC + countdown.
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(48, 36)
		[
			SNew(SVerticalBox).Visibility(EVisibility::HitTestInvisible)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)
				[
					SNew(SBox).WidthOverride(22).HeightOverride(22).Visibility(this, &SSMHud::RecVisibility)
					[ SNew(SImage).Image(FCoreStyle::Get().GetBrush("Icons.FilledCircle")).ColorAndOpacity(FLinearColor(1, 0.05f, 0.05f)) ]
				]
				+ SHorizontalBox::Slot().AutoWidth()[ Shadowed(LOCTEXT("Rec", "REC"), SMUI::Font(SMUI::EFont::Mono, 40), Phosphor) ]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0, 8, 0, 0)
			[
				SNew(SBorder).BorderImage(PanelBrush()).BorderBackgroundColor(FLinearColor(0.02f, 0.f, 0.f, 0.75f)).Padding(FMargin(16, 2))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
					[
						SNew(STextBlock).Text(LOCTEXT("Until", "TIME UNTIL FIRE")).Font(SMUI::Font(SMUI::EFont::Condensed, 16)).ColorAndOpacity(FLinearColor(1, 0.4f, 0.3f, 0.85f))
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
					[
						SNew(STextBlock).Text(this, &SSMHud::Countdown).Font(SMUI::Font(SMUI::EFont::Mono, 72)).ColorAndOpacity(this, &SSMHud::CountdownColor)
					]
					]
				]
				// What Fud is carrying.
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0, 14, 0, 0)
				[
					SNew(SBorder).BorderImage(PanelBrush()).BorderBackgroundColor(FLinearColor(0.01f, 0.01f, 0.012f, 0.7f)).Padding(FMargin(14, 6))
					[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
					[
						SNew(STextBlock).Text(LOCTEXT("Pockets", "FUD'S POCKETS")).Font(SMUI::Font(SMUI::EFont::Condensed, 15)).ColorAndOpacity(FLinearColor(0.7f, 0.85f, 0.7f, 0.85f))
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
					[
						SNew(STextBlock).Justification(ETextJustify::Right).Font(SMUI::Font(SMUI::EFont::Body, 17)).ColorAndOpacity(FLinearColor(0.92f, 0.92f, 0.86f))
						.Text_Lambda([this]()
						{
							ASMFactoryGameMode* G = GM();
							return FText::FromString(G ? FString::Join(G->GetInventory(), TEXT("\n")) : FString());
						})
					]
					]
				]
		]
		// Subtitles.
		+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Bottom).Padding(FMargin(110, 0, 110, 146))
		[
			SNew(SBox).Visibility(EVisibility::HitTestInvisible)
			[
				SAssignNew(SubtitleBox, SVerticalBox)
			]
		]
		// Status ("Fud is thinking...") and live transcript.
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 112)
		[
			Shadowed(MakeAttributeSP(this, &SSMHud::StatusText), SMUI::Font(SMUI::EFont::Condensed, 20), FLinearColor(0.8f, 0.85f, 1.f, 0.9f))
		]
		// Console bar.
		+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Bottom)
		[
			SNew(SBorder).BorderImage(PanelBrush()).BorderBackgroundColor(FLinearColor(0.03f, 0.01f, 0.01f, 0.88f)).Padding(FMargin(24, 14))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ MakeCameraButtons() ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16, 0, 0, 0)
				[
					MakeButton(LOCTEXT("Hint", "HINT [H]"),
						FOnClicked::CreateLambda([this]() { if (ASMFactoryGameMode* G = GM()) G->ReplayHint(); return FReply::Handled(); }),
						FSlateColor(FLinearColor(0.35f, 0.08f, 0.05f)), 20)
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(24, 0)
				[
					SAssignNew(Chat, SEditableTextBox)
					.Font(SMUI::Font(SMUI::EFont::Body, 20))
					.HintText(this, &SSMHud::ChatHint)
					.IsEnabled_Lambda([this]() { ASMFactoryGameMode* G = GM(); return G && G->CanTalk(); })
					.ClearKeyboardFocusOnCommit(true)
					.OnTextCommitted_Lambda([this](const FText& T, ETextCommit::Type C)
					{
						if (C == ETextCommit::OnEnter && Owner.IsValid() && !T.IsEmpty())
						{
							Owner->SubmitText(T.ToString());
							Chat->SetText(FText::GetEmpty());
						}
						FSlateApplication::Get().SetAllUserFocusToGameViewport();
					})
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 12, 0)
				[
					SNew(SButton)
					.ButtonColorAndOpacity_Lambda([this]() { return FSlateColor(Owner.IsValid() && Owner->IsTalking() ? FLinearColor(0.9f, 0.1f, 0.05f) : FLinearColor(0.18f, 0.18f, 0.2f)); })
					.ContentPadding(FMargin(18, 8))
					.IsFocusable(false)
					.IsEnabled_Lambda([this]() { ASMFactoryGameMode* G = GM(); return G && G->CanTalk(); })
					.OnPressed_Lambda([this]() { if (Owner.IsValid()) Owner->BeginTalk(); })
					.OnReleased_Lambda([this]() { if (Owner.IsValid()) Owner->EndTalk(); })
					[
						SNew(STextBlock).Text(this, &SSMHud::TalkLabel).Font(SMUI::Font(SMUI::EFont::Mono, 22)).ColorAndOpacity(FLinearColor(0.95f, 0.95f, 0.9f))
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).MinDesiredWidth(210)
					[
						SNew(SButton)
						.ButtonColorAndOpacity(this, &SSMHud::CallColor)
						.ContentPadding(FMargin(18, 10))
						.HAlign(HAlign_Center)
						.IsFocusable(false)
						.OnClicked_Lambda([this]()
						{
							if (ASMFactoryGameMode* G = GM())
							{
								if (G->GetCallState() == ESMCallState::Idle) G->PlaceCall(); else G->HangUpCall();
							}
							return FReply::Handled();
						})
						[
							SNew(STextBlock).Text(this, &SSMHud::CallLabel).Font(SMUI::Font(SMUI::EFont::Mono, 30)).ColorAndOpacity(FLinearColor::White)
						]
					]
				]
			]
		]
	];
}

TSharedRef<SWidget> SSMHud::MakeSidePanels()
{
	return SNew(SBox).WidthOverride(400).Visibility_Lambda([this]()
		{
			float Age = 0.f;
			ASMFactoryGameMode* G = GM();
			return G && !G->GetHintCard(Age).IsEmpty() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
		})
		[
			SNew(SBorder).BorderImage(PanelBrush()).BorderBackgroundColor(FLinearColor(0.08f, 0.01f, 0.005f, 0.82f)).Padding(FMargin(18, 12))
			.ColorAndOpacity_Lambda([this]()
			{
				float Age = 0.f;
				if (ASMFactoryGameMode* G = GM()) G->GetHintCard(Age);
				return FLinearColor(1, 1, 1, FMath::Clamp(FMath::Min(Age * 4.f, (14.f - Age) * 1.5f), 0.f, 1.f));
			})
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					SNew(STextBlock).Text(LOCTEXT("HintCard", "THE OVERSEER'S HINT")).Font(SMUI::Font(SMUI::EFont::BodyBold, 18)).ColorAndOpacity(FLinearColor(1.f, 0.35f, 0.2f))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Font(SMUI::Font(SMUI::EFont::Body, 18)).ColorAndOpacity(FLinearColor(0.97f, 0.92f, 0.88f)).AutoWrapText(true)
					.Text_Lambda([this]() { float Age = 0.f; ASMFactoryGameMode* G = GM(); return FText::FromString(G ? G->GetHintCard(Age) : FString()); })
				]
			]
		];
}

FText SSMHud::ChatHint() const
{
	ASMFactoryGameMode* G = GM();
	if (!G) return FText::GetEmpty();
	const bool bRadio = G->IsRadio();
	switch (G->GetCallState())
	{
	case ESMCallState::Ringing: return LOCTEXT("HintRinging", "Ringing... give Fud time to reach the phone.");
	case ESMCallState::Connected:
		if (!G->CanTalk()) return bRadio ? LOCTEXT("HintBusyRadio", "Fud is busy. Watch him on the cameras.") : LOCTEXT("HintBusy", "Fud is busy. Stay on the line and watch the cameras.");
		return LOCTEXT("HintTalk", "Hold SPACE to talk, or press ENTER to type...");
	default:
		if (G->GetStage() == ESMStage::Patrol) return LOCTEXT("HintQuiet", "Line closed. Press C to call Fud (careful: phones ring).");
		return LOCTEXT("HintCall", "Press C to call the room and talk to Fud.");
	}
}

FText SSMHud::CameraTip() const
{
	ASMFactoryGameMode* G = GM();
	if (!G || G->GetStageCameras().Num() < 2) return FText::GetEmpty();
	const int32 Active = G->GetActiveCameraIndex();
	if (TipAge < 9.f)
		return FText::FromString(FString::Printf(TEXT("This room has %d cameras: press 1-%d or click CAM. A green dot means Fud is in view."), G->GetStageCameras().Num(), G->GetStageCameras().Num()));
	if (G->IsFudVisibleOn(Active)) return FText::GetEmpty();
	for (int32 i = 0; i < G->GetStageCameras().Num(); ++i)
		if (G->IsFudVisibleOn(i)) return FText::FromString(FString::Printf(TEXT("Try CAM %d for a clearer view of Fud  [%d]"), i + 1, i + 1));
	return FText::GetEmpty();
}

void SSMHud::FocusChat()
{
	if (Chat.IsValid() && Chat->IsEnabled()) FSlateApplication::Get().SetKeyboardFocus(Chat, EFocusCause::SetDirectly);
}

bool SSMHud::IsChatFocused() const
{
	return Chat.IsValid() && Chat->HasKeyboardFocus();
}

void SSMHud::AddSubtitle(const FSMSubtitle& S)
{
	if (S.Speaker.IsEmpty())
	{
		// Stage directions go up top, out of the way of the conversation.
		TSharedRef<FLine> L = MakeShared<FLine>();
		L->S = S;
		L->Life = 4.5f + S.Text.Len() * 0.03f;
		Notices.Add(L);
		while (Notices.Num() > 2) Notices.RemoveAt(0);
		LastNoticeCount = -1;
		return;
	}
	// Fud's streamed line updates in place.
	if (Subtitles.Num() > 0 && Subtitles.Last()->S.Speaker == S.Speaker && S.Speaker == TEXT("FUD")
		&& (S.Text.StartsWith(Subtitles.Last()->S.Text.Left(10)) || Subtitles.Last()->S.Text.IsEmpty()))
	{
		Subtitles.Last()->S = S;
		Subtitles.Last()->Age = 0.f;
		Subtitles.Last()->Life = 5.f + S.Text.Len() * 0.05f;
		return; // the text attribute picks it up
	}
	TSharedRef<FLine> L = MakeShared<FLine>();
	L->S = S;
	L->Life = S.RevealSeconds + 4.f + S.Text.Len() * 0.03f;
	if (S.RevealSeconds <= 0.f) L->Life = 6.f + S.Text.Len() * 0.06f;
	Subtitles.Add(L);
	while (Subtitles.Num() > 2) Subtitles.RemoveAt(0);
	LastCount = -1; // force rebuild
}

void SSMHud::Tick(const FGeometry& G, const double Time, const float Dt)
{
	SCompoundWidget::Tick(G, Time, Dt);
	Clock += Dt;
	bool bChanged = LastCount < 0;
	for (int32 i = Subtitles.Num() - 1; i >= 0; --i)
	{
		Subtitles[i]->Age += Dt;
		if (Subtitles[i]->Age > Subtitles[i]->Life) { Subtitles.RemoveAt(i); bChanged = true; }
	}
	bool bNoticesChanged = LastNoticeCount < 0;
	for (int32 i = Notices.Num() - 1; i >= 0; --i)
	{
		Notices[i]->Age += Dt;
		if (Notices[i]->Age > Notices[i]->Life) { Notices.RemoveAt(i); bNoticesChanged = true; }
	}
	if (bNoticesChanged && NoticeBox.IsValid())
	{
		NoticeBox->ClearChildren();
		for (const TSharedRef<FLine>& L : Notices)
		{
			NoticeBox->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 2)
			[
				SNew(SBorder).BorderImage(PanelBrush()).BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.6f)).Padding(FMargin(14, 4))
				.ColorAndOpacity_Lambda([L]() { return FLinearColor(1, 1, 1, FMath::Clamp((L->Life - L->Age) * 1.5f, 0.f, 1.f)); })
				[
					SNew(STextBlock).Text(FText::FromString(L->S.Text)).Font(SMUI::Font(SMUI::EFont::Body, 19)).ColorAndOpacity(FLinearColor(0.85f, 0.88f, 0.85f))
					.Justification(ETextJustify::Center).WrapTextAt(760.f)
				]
			];
		}
		LastNoticeCount = Notices.Num();
	}

	// The camera tip shows the first time a room with several cameras comes up.
	TipAge += Dt;
	if (ASMFactoryGameMode* GMode = GM())
	{
		if ((int32)GMode->GetStage() != TipStage)
		{
			TipStage = (int32)GMode->GetStage();
			if (!bCameraTipShown && GMode->GetStageCameras().Num() > 1) { bCameraTipShown = true; TipAge = 0.f; }
		}
	}

	if (bChanged && SubtitleBox.IsValid())
	{
		SubtitleBox->ClearChildren();
		for (const TSharedRef<FLine>& L : Subtitles)
		{
			const FSMSubtitle& S = L->S;
			const FString Who = S.Speaker.IsEmpty() ? FString() : S.Speaker + TEXT("   ");
			// Voiced lines reveal word by word in time with the voice; Fud's arrive already streamed.
			auto Shown = [L]()
			{
				const FString& T = L->S.Text;
				if (L->S.RevealSeconds <= 0.f || L->Age >= L->S.RevealSeconds) return FText::FromString(T);
				int32 N = FMath::CeilToInt(T.Len() * FMath::Clamp(L->Age / L->S.RevealSeconds, 0.f, 1.f));
				while (N < T.Len() && !FChar::IsWhitespace(T[N])) ++N;
				return FText::FromString(T.Left(N));
			};
			SubtitleBox->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 2)
			[
				SNew(SBorder).BorderImage(PanelBrush()).BorderBackgroundColor(FLinearColor(0.006f, 0.008f, 0.01f, 0.86f)).Padding(FMargin(16, 6))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(STextBlock).Text(FText::FromString(Who)).Font(SMUI::Font(SMUI::EFont::BodyBold, 24)).ColorAndOpacity(S.Color)
					]
					+ SHorizontalBox::Slot().FillWidth(1.f)
					[
						SNew(STextBlock).Text_Lambda(Shown).Font(SMUI::Font(SMUI::EFont::Body, 22))
						.ColorAndOpacity(S.Speaker.IsEmpty() ? S.Color : FLinearColor(0.97f, 0.96f, 0.92f))
						.WrapTextAt(FMath::Clamp(G.GetLocalSize().X - 500.f, 260.f, 920.f))
					]
				]
			];
		}
		// Newly added slots have no desired size until the next Slate prepass.
		// Measure here so even the first frame of a streamed word is readable.
		SubtitleBox->SlatePrepass(G.GetAccumulatedLayoutTransform().GetScale());
		LastCount = Subtitles.Num();
	}
}

FText SSMHud::CamLabel() const
{
	ASMFactoryGameMode* G = GM();
	if (!G) return FText::GetEmpty();
	const int32 Stage = SMGameData::RoomNumber(G->GetStage());
	return FText::FromString(FString::Printf(TEXT("CAM %d-%d  %s"), Stage, G->GetActiveCameraIndex() + 1, *SMGameData::Stage(G->GetStage()).Title));
}

FText SSMHud::TimeStamp() const
{
	ASMFactoryGameMode* G = GM();
	// The night of the fire: 11:42 PM + elapsed; the fire is due at 12:12 AM.
	const float Elapsed = G ? ASMFactoryGameMode::TotalTime - G->GetTimeRemaining() : 0.f;
	int32 Secs = 23 * 3600 + 42 * 60 + FMath::FloorToInt(Elapsed);
	const bool bNextDay = Secs >= 24 * 3600;
	Secs %= 24 * 3600;
	const int32 H = Secs / 3600, M = (Secs / 60) % 60, S = Secs % 60;
	const int32 H12 = H % 12 == 0 ? 12 : H % 12;
	return FText::FromString(FString::Printf(TEXT("%s  %02d:%02d:%02d %s"), bNextDay ? TEXT("10-14-1994") : TEXT("10-13-1994"), H12, M, S, H >= 12 ? TEXT("PM") : TEXT("AM")));
}

FText SSMHud::Countdown() const
{
	ASMFactoryGameMode* G = GM();
	return FText::FromString(SMUI::FormatClock(G ? G->GetTimeRemaining() : 0.f));
}

FSlateColor SSMHud::CountdownColor() const
{
	ASMFactoryGameMode* G = GM();
	const float T = G ? G->GetTimeRemaining() : 0.f;
	if (T < 60.f) return FLinearColor(1.f, 0.1f, 0.05f, FMath::Fmod(Clock, 1.0) < 0.5 ? 1.f : 0.45f);
	if (T < 300.f) return FLinearColor(1.f, 0.2f, 0.08f);
	return FLinearColor(1.f, 0.42f, 0.18f);
}

FText SSMHud::CallLabel() const
{
	ASMFactoryGameMode* G = GM();
	if (!G) return FText::GetEmpty();
	if (G->IsRadio()) return LOCTEXT("Radio", "RADIO ON");
	switch (G->GetCallState())
	{
	case ESMCallState::Ringing: return FMath::Fmod(Clock, 1.0) < 0.5 ? LOCTEXT("Ringing", "RINGING") : LOCTEXT("Ringing2", "RINGING .");
	case ESMCallState::Connected: return LOCTEXT("HangUp", "HANG UP");
	default: return LOCTEXT("Call", "CALL [C]");
	}
}

FSlateColor CallColorFor(ESMCallState S)
{
	switch (S)
	{
	case ESMCallState::Ringing: return FLinearColor(0.75f, 0.55f, 0.05f);
	case ESMCallState::Connected: return FLinearColor(0.65f, 0.06f, 0.04f);
	default: return FLinearColor(0.08f, 0.45f, 0.12f);
	}
}

FSlateColor SSMHud::CallColor() const
{
	ASMFactoryGameMode* G = GM();
	return CallColorFor(G ? G->GetCallState() : ESMCallState::Idle);
}

FText SSMHud::TalkLabel() const
{
	if (Owner.IsValid() && Owner->IsTalking()) return LOCTEXT("Listening", "LISTENING...");
	if (ASMFactoryGameMode* G = GM())
	{
		if (G->GetCallState() == ESMCallState::Connected && G->GetFud() && G->GetFud()->IsBusyTalking()) return LOCTEXT("FudTalking", "FUD TALKING");
		if (G->GetFudStatus().StartsWith(TEXT("Fud is thinking"))) return LOCTEXT("FudThinking", "FUD THINKING");
	}
	return LOCTEXT("Talk", "HOLD TO TALK");
}

FText SSMHud::StatusText() const
{
	if (!Owner.IsValid()) return FText::GetEmpty();
	if (Owner->IsTalking())
	{
		const FString T = Owner->GetLiveTranscript();
		return FText::FromString(T.IsEmpty() ? FString(TEXT("(listening...)")) : FString::Printf(TEXT("\"%s\""), *T));
	}
	const FString Mic = Owner->GetMicProblem();
	if (!Mic.IsEmpty()) return FText::FromString(Mic);
	ASMFactoryGameMode* G = GM();
	if (!G) return FText::GetEmpty();
	if (!G->IsFudReady()) return LOCTEXT("Brain", "(Fud's brain is warming up...)");
	// Only trouble shows here; the call state lives in the chat box and the buttons.
	if (G->GetFudStatus().StartsWith(TEXT("Static"))) return FText::FromString(G->GetFudStatus());
	return FText::GetEmpty();
}

EVisibility SSMHud::RecVisibility() const
{
	return FMath::Fmod(Clock, 1.4) < 0.9 ? EVisibility::HitTestInvisible : EVisibility::Hidden;
}

// ── Pause ─────────────────────────────────────────────────────────────────────

void SSMPauseMenu::Construct(const FArguments& InArgs)
{
	Owner = InArgs._Owner;
	USMGameInstance* GI = Owner.IsValid() ? USMGameInstance::Get(Owner.Get()) : nullptr;
	auto Btn = [this](const FText& L, TFunction<void()> Fn)
	{
		return SNew(SButton).ContentPadding(FMargin(30, 10)).HAlign(HAlign_Center).ButtonColorAndOpacity(FLinearColor(0.2f, 0.05f, 0.04f))
			.OnClicked_Lambda([Fn]() { Fn(); return FReply::Handled(); })
			[ SNew(STextBlock).Text(L).Font(SMUI::Font(SMUI::EFont::Condensed, 30)).ColorAndOpacity(SMUI::Bone()) ];
	};
	TWeakObjectPtr<USMGameInstance> WeakGI(GI);
	TSharedRef<SVerticalBox> Transcript = SNew(SVerticalBox);
	ASMFactoryGameMode* GM = Owner.IsValid() ? Owner->GetWorld()->GetAuthGameMode<ASMFactoryGameMode>() : nullptr;
	if (GM)
	{
		const auto& History = GM->GetCallHistory();
		for (int32 i = History.Num() - 1; i >= 0; --i)
		{
			const auto& Entry = History[i];
			Transcript->AddSlot().AutoHeight().Padding(0, 4, 24, 4)
			[ SNew(STextBlock).Text(FText::FromString(Entry.Speaker)).Font(SMUI::Font(SMUI::EFont::Mono, 23)).ColorAndOpacity(Entry.Color) ];
			Transcript->AddSlot().AutoHeight().Padding(0, 0, 24, 18)
			[ SNew(STextBlock).Text(FText::FromString(Entry.Text)).WrapTextAt(580.f).Font(SMUI::Font(SMUI::EFont::Body, 20)).ColorAndOpacity(SMUI::Bone()) ];
		}
		if (History.IsEmpty())
			Transcript->AddSlot().AutoHeight()[ SNew(STextBlock).Text(LOCTEXT("EmptyLog", "Ring the phone to start your first call.")).Font(SMUI::Font(SMUI::EFont::Body, 20)).ColorAndOpacity(SMUI::Bone()) ];
	}
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()[ SNew(SImage).Image(SMUI::WhiteBrush()).ColorAndOpacity(FLinearColor(0, 0, 0, 0.7f)) ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
			[
			SNew(SBorder).BorderImage(PanelBrush()).BorderBackgroundColor(FLinearColor(.012f, .009f, .009f, .94f)).Padding(52)
			[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0,0,72,0)
			[
			SNew(SBox).WidthOverride(545)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 30)
				[ SNew(STextBlock).Text(LOCTEXT("Paused", "PAUSED")).Font(SMUI::Font(SMUI::EFont::Title, 72)).ColorAndOpacity(SMUI::Ember()) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[ Btn(LOCTEXT("Resume", "Resume"), [this]() { if (Owner.IsValid()) Owner->TogglePause(); }) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[ Btn(LOCTEXT("ToMenu", "Save & Main Menu"), [this]() { if (Owner.IsValid()) Owner->QuitToMenu(); }) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[ Btn(LOCTEXT("Quit", "Save & Quit"), [this]()
				{
					if (Owner.IsValid()) UKismetSystemLibrary::QuitGame(Owner.Get(), Owner.Get(), EQuitPreference::Quit, false);
				}) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 24, 0, 4)
				[ SNew(STextBlock).Text(LOCTEXT("Vol", "Volume")).Font(SMUI::Font(SMUI::EFont::Condensed, 22)).ColorAndOpacity(SMUI::Bone()) ]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SSlider)
					.Value(GI ? GI->GetSave()->MasterVolume : 1.f)
					.OnValueChanged_Lambda([WeakGI](float V) { if (WeakGI.IsValid()) { WeakGI->GetSave()->MasterVolume = V; WeakGI->ApplyVolume(); } })
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 24, 0, 0)
				[
					SNew(STextBlock).AutoWrapText(true).Font(SMUI::Font(SMUI::EFont::Body, 18)).ColorAndOpacity(FLinearColor(1, 1, 1, 0.7f))
					.Text(LOCTEXT("Keys", "C  call / hang up      SPACE or left click (hold)  talk      ENTER  type\n1-3 / TAB  cameras      Wheel  zoom      WASD / right-drag  pan\nH  repeat the Overseer's hint      ESC  pause"))
				]
			]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride(640).HeightOverride(560)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 18)
					[ SNew(STextBlock).Text(LOCTEXT("CallLog", "CALL LOG   /   LATEST FIRST")).Font(SMUI::Font(SMUI::EFont::Mono, 30)).ColorAndOpacity(SMUI::Ember()) ]
					+ SVerticalBox::Slot().FillHeight(1.f)
					[ SNew(SScrollBox) + SScrollBox::Slot()[ Transcript ] ]
				]
			]
			]
			]
		]
	];
}

// ── Main menu ─────────────────────────────────────────────────────────────────

TSharedRef<SWidget> SSMMainMenu::MenuButton(const FText& Label, FOnClicked OnClick, TAttribute<bool> Enabled)
{
	TSharedPtr<STextBlock> Caption;
	TSharedPtr<SBorder> Marker;
	TSharedRef<SButton> Button = SNew(SButton)
		.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
		.ContentPadding(FMargin(0, 7))
		.Cursor(EMouseCursor::Hand)
		.OnClicked(OnClick)
		.IsEnabled(Enabled)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 16, 0)
			[
				SNew(SBox).WidthOverride(5.f).HeightOverride(29.f)
				[ SAssignNew(Marker, SBorder).BorderImage(PanelBrush()) ]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SAssignNew(Caption, STextBlock).Text(Label).Font(SMUI::Font(SMUI::EFont::Condensed, 34))
				.ShadowOffset(FVector2D(1, 2)).ShadowColorAndOpacity(FLinearColor(0, 0, 0, .9f))
			]
		];
	TWeakPtr<SButton> Weak = Button;
	auto IsActive = [Weak]()
	{
		auto B = Weak.Pin();
		return B && B->IsEnabled() && (B->IsHovered() || B->HasKeyboardFocus());
	};
	Marker->SetBorderBackgroundColor(TAttribute<FSlateColor>::CreateLambda([IsActive]()
	{
		return FSlateColor(IsActive() ? SMUI::Ember() : FLinearColor(.65f, .26f, .16f, .32f));
	}));
	Caption->SetColorAndOpacity(TAttribute<FSlateColor>::CreateLambda([IsActive]()
	{
		return FSlateColor(IsActive() ? SMUI::Ember() : SMUI::Bone());
	}));
	return Button;
}

void SSMMainMenu::Construct(const FArguments& InArgs)
{
	Owner = InArgs._Owner;
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()[ SNew(SImage).Image(SMUI::WhiteBrush()).ColorAndOpacity(FLinearColor(0.02f, 0.005f, 0.005f, 0.08f)) ]
		+ SOverlay::Slot()
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFill).Visibility(Owner.IsValid() && Owner->HasBooth() ? EVisibility::Collapsed : EVisibility::Visible)
			[ SNew(SImage).Image(SMUI::ImageBrush(TEXT("/Game/UI/T_MenuBackground.T_MenuBackground"), FVector2D(1920, 1080))) ]
		]
		// Darken the left side for legibility.
		+ SOverlay::Slot()
		[
			SNew(SImage).Image(SMUI::ImageBrush(TEXT("/Game/UI/T_LeftGradient.T_LeftGradient"), FVector2D(1920, 1080)))
		]
		+ SOverlay::Slot()
		[
			SNew(SBorder).BorderImage(PanelBrush()).Padding(0)
			.BorderBackgroundColor_Lambda([this]()
			{
				return FSlateColor(FLinearColor(0.01f, 0.005f, 0.006f, Switcher.IsValid() && Switcher->GetActiveWidgetIndex() != 0 ? .83f : 0.f));
			})
			[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
			[
			SNew(SBox).WidthOverride(1920.f).HeightOverride(1080.f)
			[
			SAssignNew(Switcher, SWidgetSwitcher)
			+ SWidgetSwitcher::Slot()[ MakeMenuPage() ]
			+ SWidgetSwitcher::Slot()[ MakeSetupPage() ]
			+ SWidgetSwitcher::Slot()[ MakeCreditsPage() ]
			+ SWidgetSwitcher::Slot()[ MakeRestartPage() ]
			]
			]
			]
		]
		+ SOverlay::Slot().VAlign(VAlign_Bottom)
		[
			SNew(SBox).HeightOverride(124).Visibility(EVisibility::HitTestInvisible)
			[ SNew(SImage).Image(SMUI::WhiteBrush()).ColorAndOpacity(FLinearColor(.006f, .003f, .002f, .82f)) ]
		]
		// Made with Tryll Engine (official wordmark + link).
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 14)
		[
			SNew(SButton)
			.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
			.ContentPadding(0)
			.Cursor(EMouseCursor::Hand)
			.ToolTipText(LOCTEXT("TryllTip", "Open tryllengine.com"))
			.OnClicked_Lambda([]() { FPlatformProcess::LaunchURL(TEXT("https://tryllengine.com/"), nullptr, nullptr); return FReply::Handled(); })
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 16, 0)
					[
						SNew(STextBlock).Text(LOCTEXT("MadeWith", "MADE WITH")).Font(SMUI::Font(SMUI::EFont::BodyBold, 26)).ColorAndOpacity(SMUI::Bone())
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SBox).WidthOverride(240).HeightOverride(65)
						[ SNew(SImage).Image(SMUI::ImageBrush(TEXT("/Game/UI/T_TryllLogo.T_TryllLogo"), FVector2D(240, 65))) ]
					]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 4, 0, 0)
				[
					SNew(STextBlock).Text(LOCTEXT("TryllUrl", "tryllengine.com"))
					.Font(SMUI::Font(SMUI::EFont::Body, 18)).ColorAndOpacity(FLinearColor(1.f, 0.55f, 0.3f))
				]
			]
		]
	];
	ShowPage(0);
}

TSharedRef<SWidget> SSMMainMenu::MakeMenuPage()
{
	USMGameInstance* GI = Owner.IsValid() ? USMGameInstance::Get(Owner.Get()) : nullptr;
	const bool bCanContinue = GI && GI->GetSave()->bRunInProgress;
	TWeakObjectPtr<ASMMenuController> O = Owner;
	return SNew(SBox).HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(FMargin(130, 0, 0, 80))
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock).Text(LOCTEXT("Desk", "S U G A R B E L L E    /    N I G H T   S H I F T")).Font(SMUI::Font(SMUI::EFont::Mono, 21))
			.ColorAndOpacity(FLinearColor(.94f, .7f, .5f))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
		[
			SNew(STextBlock).Text(LOCTEXT("Title", "SIMPLEMINDED")).Font(SMUI::Font(SMUI::EFont::Title, 118))
			.ColorAndOpacity(SMUI::Ember()).ShadowOffset(FVector2D(4, 4)).ShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.9f))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 44)
		+ SVerticalBox::Slot().AutoHeight()
		[
			MenuButton(bCanContinue ? LOCTEXT("Continue", "Continue") : LOCTEXT("Start", "Begin Your Penance"),
				FOnClicked::CreateLambda([this, O, bCanContinue]()
				{
					USMGameInstance* G = O.IsValid() ? USMGameInstance::Get(O.Get()) : nullptr;
					if (G && (!G->GetSave()->bSetupDone || !G->AreModelsReady())) { bPendingStart = true; ShowPage(1); return FReply::Handled(); }
					if (O.IsValid()) { if (bCanContinue) O->ContinueGame(); else O->StartNewGame(); }
					return FReply::Handled();
				}))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).Visibility(bCanContinue ? EVisibility::Visible : EVisibility::Collapsed)
			[
				MenuButton(LOCTEXT("NewGame", "Start Over"), FOnClicked::CreateLambda([this]()
				{
					ShowPage(3);
					return FReply::Handled();
				}))
			]
		]
		+ SVerticalBox::Slot().AutoHeight()[ MenuButton(LOCTEXT("Setup", "Audio & Tryll setup"), FOnClicked::CreateLambda([this]() { bPendingStart = false; ShowPage(1); return FReply::Handled(); })) ]
		+ SVerticalBox::Slot().AutoHeight()[ MenuButton(LOCTEXT("Credits", "Credits"), FOnClicked::CreateLambda([this]() { ShowPage(2); return FReply::Handled(); })) ]
		+ SVerticalBox::Slot().AutoHeight()[ MenuButton(LOCTEXT("Quit", "Quit"), FOnClicked::CreateLambda([O]()
		{
			if (O.IsValid()) UKismetSystemLibrary::QuitGame(O.Get(), O.Get(), EQuitPreference::Quit, false);
			return FReply::Handled();
		})) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(6, 30, 0, 0)
		[
			SNew(STextBlock).Font(SMUI::Font(SMUI::EFont::Condensed, 20)).ColorAndOpacity(FLinearColor(1, 1, 1, 0.55f))
			.Text_Lambda([O]()
			{
				USMGameInstance* G = O.IsValid() ? USMGameInstance::Get(O.Get()) : nullptr;
				if (!G) return FText::GetEmpty();
				const USMSaveGame* S = G->GetSave();
				FString Rec = FString::Printf(TEXT("Souls saved: %d    Sentences extended: %d"), S->Wins, S->Losses);
				if (S->BestTimeSeconds > 0.f) Rec += FString::Printf(TEXT("    Best time: %s"), *SMUI::FormatClock(S->BestTimeSeconds));
				return FText::FromString(Rec);
			})
		]
	];
}

TSharedRef<SWidget> SSMMainMenu::MakeSetupPage()
{
	TWeakObjectPtr<ASMMenuController> O = Owner;
	auto Heading = [](const FText& T)
	{
		return SNew(STextBlock).Text(T).Font(SMUI::Font(SMUI::EFont::Condensed, 34)).ColorAndOpacity(SMUI::Ember());
	};
	auto Body = [](const TAttribute<FText>& T, float Alpha = 0.85f)
	{
		return SNew(STextBlock).Text(T).Font(SMUI::Font(SMUI::EFont::Body, 21)).ColorAndOpacity(FLinearColor(0.93f, 0.89f, 0.8f, Alpha)).AutoWrapText(true);
	};
	auto SmallBtn = [](const FText& L, FOnClicked C)
	{
		return SNew(SButton).ContentPadding(FMargin(18, 6)).ButtonColorAndOpacity(FLinearColor(0.25f, 0.06f, 0.04f)).OnClicked(C)
			[ SNew(STextBlock).Text(L).Font(SMUI::Font(SMUI::EFont::Condensed, 24)).ColorAndOpacity(SMUI::Bone()) ];
	};

	return SNew(SBox).HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(FMargin(130, 40, 0, 120)).WidthOverride(980)
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
		[
			SNew(STextBlock).Text(LOCTEXT("Check", "Before you begin")).Font(SMUI::Font(SMUI::EFont::Title, 72)).ColorAndOpacity(SMUI::Ember())
		]
		// Speakers
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 4)[ Heading(LOCTEXT("Speakers", "1. Speakers")) ]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 16, 0)
			[
				SmallBtn(LOCTEXT("PlayTest", "Play test sound"), FOnClicked::CreateLambda([this, O]()
				{
					if (O.IsValid())
					{
						if (USoundBase* S = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/SFX_PhoneRing.SFX_PhoneRing"))) UGameplayStatics::PlaySound2D(O.Get(), S);
					}
					bHeardSpeaker = true;
					return FReply::Handled();
				}))
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[ Body(LOCTEXT("SpeakersBody", "You should hear a telephone ring. Headphones recommended, so Fud doesn't hear himself.")) ]
		]
		// Microphone
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 22, 0, 4)[ Heading(LOCTEXT("Mic", "2. Microphone")) ]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 16, 0)
			[
				SNew(SButton).ContentPadding(FMargin(18, 6))
				.ButtonColorAndOpacity_Lambda([this]() { return FSlateColor(bMicTesting ? FLinearColor(0.8f, 0.08f, 0.04f) : FLinearColor(0.25f, 0.06f, 0.04f)); })
				.OnPressed_Lambda([this]() { BeginMicTest(); })
				.OnReleased_Lambda([this]() { EndMicTest(); })
				.IsEnabled_Lambda([O]() { USMGameInstance* G = O.IsValid() ? USMGameInstance::Get(O.Get()) : nullptr; return G && G->AreModelsReady(); })
				[
					SNew(STextBlock).Font(SMUI::Font(SMUI::EFont::Condensed, 24)).ColorAndOpacity(SMUI::Bone())
					.Text_Lambda([this]() { return bMicTesting ? LOCTEXT("Listening2", "Listening... (release when done)") : LOCTEXT("HoldMic", "Hold and say something"); })
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				Body(TAttribute<FText>::CreateLambda([this, O]()
				{
					if (O.IsValid() && O->Voice && O->Voice->IsMicrophoneUnavailable())
						return FText::FromString(FString(TEXT("No microphone found: ")) + O->Voice->GetMicrophoneStatusMessage() + TEXT(". You can still type to Fud."));
					if (MicTranscript.IsEmpty()) return LOCTEXT("MicBody", "Speech recognition runs offline on your PC. Try: \"Fud, go pull the blue lever.\"");
					return FText::FromString(FString::Printf(TEXT("Heard: \"%s\""), *MicTranscript));
				}))
			]
		]
		// Models
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 22, 0, 4)[ Heading(LOCTEXT("Models", "3. Tryll Engine Initialization")) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
		[
			SAssignNew(ModelList, SVerticalBox)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 30, 0, 0)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 40, 0)
			[
				MenuButton(LOCTEXT("Ready", "I'm ready"), FOnClicked::CreateLambda([this, O]()
				{
					if (USMGameInstance* G = O.IsValid() ? USMGameInstance::Get(O.Get()) : nullptr)
					{
						G->GetSave()->bSetupDone = true;
						G->WriteSave();
					}
					if (bPendingStart && O.IsValid())
					{
						USMGameInstance* GI = USMGameInstance::Get(O.Get());
						if (!bRestart && GI && GI->GetSave()->bRunInProgress) O->ContinueGame();
						else O->StartNewGame();
					}
					else ShowPage(0);
					return FReply::Handled();
				}), TAttribute<bool>::CreateLambda([O]() { USMGameInstance* G = O.IsValid() ? USMGameInstance::Get(O.Get()) : nullptr; return G && G->AreModelsReady(); }))
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				MenuButton(LOCTEXT("Back", "Back"), FOnClicked::CreateLambda([this]() { ShowPage(0); return FReply::Handled(); }))
			]
		]
	];
}

TSharedRef<SWidget> SSMMainMenu::MakeRestartPage()
{
	return SNew(SBox).HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(FMargin(130, 40, 0, 120))
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[ SNew(STextBlock).Text(LOCTEXT("RestartTitle", "Start over?")).Font(SMUI::Font(SMUI::EFont::Title, 70)).ColorAndOpacity(SMUI::Ember()) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 15, 0, 35)
		[ SNew(STextBlock).Text(LOCTEXT("RestartWarn", "This will erase your current shift. Your records will stay.")).Font(SMUI::Font(SMUI::EFont::Body, 26)).ColorAndOpacity(SMUI::Bone()) ]
		+ SVerticalBox::Slot().AutoHeight()
		[ MenuButton(LOCTEXT("Keep", "Keep my save"), FOnClicked::CreateLambda([this]() { ShowPage(0); return FReply::Handled(); })) ]
		+ SVerticalBox::Slot().AutoHeight()
		[ MenuButton(LOCTEXT("RestartConfirm", "Erase shift and begin again"), FOnClicked::CreateLambda([this]()
		{
			if (Owner.IsValid())
			{
				USMGameInstance* G = USMGameInstance::Get(Owner.Get());
				if (G && (!G->GetSave()->bSetupDone || !G->AreModelsReady())) { bRestart = bPendingStart = true; ShowPage(1); }
				else Owner->StartNewGame();
			}
			return FReply::Handled();
		})) ]
	];
}

TSharedRef<SWidget> SSMMainMenu::MakeCreditsPage()
{
	return SNew(SBox).HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(FMargin(130, 40, 0, 120)).WidthOverride(1100)
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 20)
		[ SNew(STextBlock).Text(LOCTEXT("CreditsT", "Credits")).Font(SMUI::Font(SMUI::EFont::Title, 72)).ColorAndOpacity(SMUI::Ember()) ]
		+ SVerticalBox::Slot().MaxHeight(620)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()
			[
				SNew(STextBlock).AutoWrapText(true).Font(SMUI::Font(SMUI::EFont::Body, 21)).ColorAndOpacity(SMUI::Bone())
				.Text(LOCTEXT("CreditsBody",
					"A game by Coeurnix for the AI Companion Jam. Made with Tryll Engine.\n\n"
					"Fud's mind, voice and ears run on the Tryll Engine (tryllengine.com): on-device language, speech synthesis and speech recognition.\n"
					"Language model: Abiray/Qwen3.5-9B-abliterated-GGUF (Q4_K_M), based on Qwen3.5 9B.\n"
					"Voice: Pocket TTS by Kyutai (CC BY 4.0), voice cloned from a Qwen3-TTS designed reference.\n"
					"Speech recognition: NVIDIA Parakeet TDT 0.6B v3 (CC BY 4.0). Voice activity detection: Silero VAD (MIT).\n\n"
					"Fud: Microsoft Rocketbox avatar library (MIT).\n"
					"Fonts: Creepster by Sideshow, VT323 by Peter Hull, Barlow by Jeremy Tribby (SIL Open Font License).\n"
					"Environments and cinematics: Blender, WanGP, Qwen Image 2.1 and Qwen3-TTS.\n"
					"Music: original score rendered with Symphonizer and Orchestral Tools. Intent recognition: all-MiniLM-L6-v2.\n"
					"Built with Unreal Engine 5.\n\n"
					"No candy was harmed. Several were eaten."))
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 30, 0, 0)
		[ MenuButton(LOCTEXT("Back2", "Back"), FOnClicked::CreateLambda([this]() { ShowPage(0); return FReply::Handled(); })) ]
	];
}

void SSMMainMenu::ShowPage(int32 Page)
{
	if (Page == 0) { bPendingStart = false; bRestart = false; }
	if (Page != 1 && bMicTesting) EndMicTest();
	if (Switcher.IsValid()) Switcher->SetActiveWidgetIndex(Page);
	if (Page == 1 && Owner.IsValid())
	{
		if (USMGameInstance* G = USMGameInstance::Get(Owner.Get())) G->PrepareModels();
	}
}

bool SSMMainMenu::HandleBack()
{
	if (Switcher.IsValid() && Switcher->GetActiveWidgetIndex() != 0) { ShowPage(0); return true; }
	return false;
}

void SSMMainMenu::BeginMicTest()
{
	if (!Owner.IsValid() || !Owner->Voice) return;
	bMicTesting = true;
	GSMMenuTranscript.Reset();
	MicTranscript.Reset();
	Owner->Voice->BeginUtterance(nullptr);
}

void SSMMainMenu::EndMicTest()
{
	if (!Owner.IsValid() || !Owner->Voice) return;
	bMicTesting = false;
	Owner->Voice->EndUtterance();
}

void SSMMainMenu::Tick(const FGeometry& G, const double Time, const float Dt)
{
	SCompoundWidget::Tick(G, Time, Dt);
	Glow += Dt;

	// Live transcript (component delegate is dynamic; poll a cached value set by the controller instead).
	if (Owner.IsValid())
	{
		if (!GSMMenuTranscript.IsEmpty()) MicTranscript = GSMMenuTranscript;
	}

	// Build the component rows once; every value inside is a live attribute, so nothing is re-laid out.
	if (bModelRowsBuilt || !ModelList.IsValid() || !Owner.IsValid()) return;
	USMGameInstance* GI = USMGameInstance::Get(Owner.Get());
	if (!GI) return;
	bModelRowsBuilt = true;
	TWeakObjectPtr<ASMMenuController> O = Owner;
	auto State = [O](int32 I) -> const FSMModelState*
	{
		USMGameInstance* G = O.IsValid() ? USMGameInstance::Get(O.Get()) : nullptr;
		return G && G->GetModelStates().IsValidIndex(I) ? &G->GetModelStates()[I] : nullptr;
	};
	ModelList->AddSlot().AutoHeight()
	[
		SNew(STextBlock).Font(SMUI::Font(SMUI::EFont::Body, 20)).ColorAndOpacity(FLinearColor(1, 0.75f, 0.4f))
		.Visibility_Lambda([O]() { USMGameInstance* G = O.IsValid() ? USMGameInstance::Get(O.Get()) : nullptr; return G && !G->IsTryllConnected() ? EVisibility::Visible : EVisibility::Collapsed; })
		.Text_Lambda([O]() { USMGameInstance* G = O.IsValid() ? USMGameInstance::Get(O.Get()) : nullptr; return G ? FText::FromString(G->GetTryllStatusText()) : FText::GetEmpty(); })
	];
	static FProgressBarStyle BarStyle = []()
	{
		FProgressBarStyle S = FCoreStyle::Get().GetWidgetStyle<FProgressBarStyle>("ProgressBar");
		FSlateBrush Bg = *SMUI::WhiteBrush();
		Bg.TintColor = FSlateColor(FLinearColor(1, 1, 1, 0.12f));
		FSlateBrush Fill = *SMUI::WhiteBrush();
		Fill.TintColor = FSlateColor(FLinearColor::White);
		S.SetBackgroundImage(Bg).SetFillImage(Fill).SetMarqueeImage(Fill);
		return S;
	}();
	for (int32 I = 0; I < GI->GetModelStates().Num(); ++I)
	{
		const FSMModelState& M = GI->GetModelStates()[I];
		ModelList->AddSlot().AutoHeight().Padding(0, 3)
		[
			SNew(SHorizontalBox)
			.ToolTipText(FText::FromString(M.Tip))
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(110)
				[ SNew(STextBlock).Text(FText::FromString(M.Label)).Font(SMUI::Font(SMUI::EFont::BodyBold, 22)).ColorAndOpacity(SMUI::Bone()).ToolTipText(FText::FromString(M.Tip)) ]
			]
			+ SHorizontalBox::Slot().FillWidth(0.5f).VAlign(VAlign_Center).Padding(10, 0)
			[
				SNew(SBox).HeightOverride(8)
				[
					SNew(SProgressBar)
					.Style(&BarStyle)
					.Percent_Lambda([State, I]() -> TOptional<float> { const FSMModelState* S = State(I); return S ? (S->bReady ? 1.f : S->Percent / 100.f) : 0.f; })
					.FillColorAndOpacity_Lambda([State, I]() { const FSMModelState* S = State(I); return FSlateColor(S && S->bReady ? FLinearColor(0.3f, 0.8f, 0.35f) : SMUI::Ember()); })
				]
			]
			+ SHorizontalBox::Slot().FillWidth(0.5f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Font(SMUI::Font(SMUI::EFont::Condensed, 20))
				.Text_Lambda([State, I]()
				{
					const FSMModelState* S = State(I);
					if (!S) return FText::GetEmpty();
					if (S->bReady) return FText::FromString(TEXT("ready"));
					if (!S->Error.IsEmpty()) return FText::FromString(TEXT("error: ") + S->Error.Left(90));
					if (S->bDownloading) return FText::FromString(FString::Printf(TEXT("downloading %.0f%%"), S->Percent));
					return FText::FromString(TEXT("waiting"));
				})
				.ColorAndOpacity_Lambda([State, I]()
				{
					const FSMModelState* S = State(I);
					if (S && S->bReady) return FSlateColor(FLinearColor(0.5f, 1.f, 0.55f));
					if (S && !S->Error.IsEmpty()) return FSlateColor(FLinearColor(1, 0.4f, 0.3f));
					return FSlateColor(FLinearColor(0.93f, 0.89f, 0.8f));
				})
			]
		];
	}
}

#undef LOCTEXT_NAMESPACE
