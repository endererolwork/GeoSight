// Copyright (c) 2026 Ender Erol. MIT License.

#include "UI/WhatIfPanel.h"

#include "Patrol/PatrolVehicle.h"
#include "Scenario/ScenarioComparer.h"
#include "Styling/CoreStyle.h"
#include "UI/GeoSightPlayerController.h"
#include "Visualization/ColorMap.h"
#include "Visualization/OverlayPalette.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SGridPanel.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "GeoSightWhatIf"

using namespace GeoSight;

namespace
{
	const FLinearColor PanelColor(0.006f, 0.009f, 0.014f, 0.93f);  // nearly opaque: readable over bright terrain
	const FLinearColor TextColor(0.92f, 0.94f, 0.96f);
	const FLinearColor MutedColor(0.50f, 0.56f, 0.62f);
	const FLinearColor HeadingColor(1.0f, 0.72f, 0.15f);
	constexpr float ControlPanelWidth = 350.0f;
	constexpr float GuideWidth = 450.0f;
	constexpr float GuideTextWidth = 285.0f;

	TSharedRef<STextBlock> MakeText(const FText& Text, const FLinearColor& Color = TextColor, int32 Size = 10, const ANSICHAR* Style = "Regular")
	{
		return SNew(STextBlock).Text(Text).ColorAndOpacity(Color).Font(FCoreStyle::GetDefaultFontStyle(Style, Size));
	}

	TSharedRef<STextBlock> MakeHeading(const FText& Text)
	{
		return MakeText(Text, HeadingColor, 11, "Bold");
	}

	TSharedRef<SWidget> MakeCard(const TSharedRef<SWidget>& Content)
	{
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(PanelColor)
			.Padding(12.0f)
			[
				Content
			];
	}

	TSharedRef<SWidget> MakeSwatch(const FColor& Color, float Width, float Height)
	{
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(Color))
			.Padding(0.0f)
			[
				SNew(SBox).WidthOverride(Width).HeightOverride(Height)
			];
	}

	/** Two-column row of the guide: a key or a colour swatch, then its meaning. */
	void AddGuideRow(SVerticalBox& Box, const TSharedRef<SWidget>& Left, const FText& Meaning)
	{
		Box.AddSlot().AutoHeight().Padding(0.0f, 1.5f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(125.0f).HAlign(HAlign_Left).VAlign(VAlign_Top)[Left]]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride(GuideTextWidth)
				[
					SNew(STextBlock).Text(Meaning).ColorAndOpacity(TextColor).AutoWrapText(true).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
				]
			]
		];
	}

	void AddKeyRow(SVerticalBox& Box, const FText& Key, const FText& Meaning)
	{
		AddGuideRow(Box, MakeText(Key, FLinearColor::White, 9, "Bold"), Meaning);
	}

	void AddColorRow(SVerticalBox& Box, const FColor& Color, const FText& Meaning)
	{
		AddGuideRow(Box, MakeSwatch(Color, 60.0f, 12.0f), Meaning);
	}

	void AddHeading(SVerticalBox& Box, const FText& Text)
	{
		Box.AddSlot().AutoHeight().Padding(0.0f, 8.0f, 0.0f, 3.0f)[MakeHeading(Text)];
	}
}

void SWhatIfPanel::Construct(const FArguments& InArgs)
{
	Controller = InArgs._Controller;
	Comparer = InArgs._Comparer;
	Patrol = InArgs._Patrol;
	if (Comparer.IsValid())
	{
		DetectionRangeMeters = static_cast<float>(Comparer->GetScenario(true).Model.DetectionHalfRangeMeters);
		ExposureWeight = static_cast<float>(Comparer->GetScenario(true).ExposureWeight);
	}

	// The panel spans the viewport; only its children take clicks, the rest go to the game.
	SetVisibility(EVisibility::SelfHitTestInvisible);

	ChildSlot
	[
		SNew(SOverlay)
		.Visibility(EVisibility::SelfHitTestInvisible)
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(14.0f)
		[
			SNew(SVerticalBox)
			.Visibility(EVisibility::SelfHitTestInvisible)
			+ SVerticalBox::Slot().AutoHeight()[MakeControlPanel()]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 10.0f, 0.0f, 0.0f)[MakePatrolCard()]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.0f, 40.0f, 0.0f, 0.0f)
		[
			MakeBanner()
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(14.0f)
		[
			SNew(SBox)
			.Visibility_Lambda([this]() { return bHelpVisible ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
			[
				MakeGuide()
			]
		]
	];
}

TSharedRef<SWidget> SWhatIfPanel::MakeControlPanel()
{
	using FController = AGeoSightPlayerController;
	const TSharedRef<SWidget> ProbabilityScale = MakeScale(Visualization::FViridisColorMap(),
		LOCTEXT("ScaleSeen", "Chance that a target there is seen"), LOCTEXT("Seen0", "0 %"), LOCTEXT("Seen50", "50 %"), LOCTEXT("Seen100", "100 %"));
	ProbabilityScale->SetVisibility(TAttribute<EVisibility>::CreateLambda([this]() { return IsShowingDifference() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; }));
	const TSharedRef<SWidget> DifferenceScale = MakeScale(Visualization::FDivergingColorMap(),
		LOCTEXT("ScaleChange", "Change from A to B"), LOCTEXT("SeenLess", "seen less"), LOCTEXT("SeenSame", "same"), LOCTEXT("SeenMore", "seen more"));
	DifferenceScale->SetVisibility(TAttribute<EVisibility>::CreateLambda([this]() { return IsShowingDifference() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; }));

	const FMargin Gap(0.0f, 8.0f, 0.0f, 0.0f);
	return MakeCard(
		SNew(SBox).WidthOverride(ControlPanelWidth)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[MakeText(LOCTEXT("Title", "GeoSight: who can see what?"), FLinearColor::White, 14, "Bold")]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 0.0f)
			[
				SNew(STextBlock).Text(this, &SWhatIfPanel::ModeText).ColorAndOpacity(HeadingColor).Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(Gap)[MakeResultsTable()]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
			[
				SNew(STextBlock).Text(this, &SWhatIfPanel::StatusText).ColorAndOpacity(MutedColor).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(Gap)
			[
				SNew(STextBlock).Text(this, &SWhatIfPanel::ViewText).ColorAndOpacity(TextColor).Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[MakeButton(LOCTEXT("ViewA", "A (1)"), [](FController& C) { C.ShowScenarioA(); })]
				+ SHorizontalBox::Slot().AutoWidth()[MakeButton(LOCTEXT("ViewB", "B (2)"), [](FController& C) { C.ShowScenarioB(); })]
				+ SHorizontalBox::Slot().AutoWidth()[MakeButton(LOCTEXT("ViewDiff", "Change (3)"), [](FController& C) { C.ShowDifference(); })]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(Gap)[ProbabilityScale]
			+ SVerticalBox::Slot().AutoHeight()[DifferenceScale]
			+ SVerticalBox::Slot().AutoHeight().Padding(Gap)
			[
				MakeSlider(LOCTEXT("Range", "B: 50 % detection range (m)"), 100.0f, 5000.0f, DetectionRangeMeters,
					[this](float Value) { if (Controller.IsValid()) { Controller->SetDetectionHalfRange(Value); } })
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				MakeSlider(LOCTEXT("Weight", "B: how hard the route avoids being seen"), 0.0f, 50.0f, ExposureWeight,
					[this](float Value) { if (Controller.IsValid()) { Controller->SetExposureWeight(Value); } })
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Text(this, &SWhatIfPanel::WeatherText).ColorAndOpacity(TextColor).Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
				]
				+ SHorizontalBox::Slot().AutoWidth()[MakeButton(LOCTEXT("Weather", "Weather (V)"), [](FController& C) { C.CycleWeather(); })]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[MakeButton(LOCTEXT("Compare", "Compare (C)"), [](FController& C) { C.CompareScenarios(); })]
				+ SHorizontalBox::Slot().AutoWidth()[MakeButton(LOCTEXT("Reset", "Reset B (R)"), [](FController& C) { C.ResetScenarioB(); })]
				+ SHorizontalBox::Slot().AutoWidth()[MakeButton(LOCTEXT("Guide", "Guide (H)"), [](FController& C) { C.ToggleHelp(); })]
			]
		]);
}

TSharedRef<SWidget> SWhatIfPanel::MakeGuide()
{
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);

	Box->AddSlot().AutoHeight()[MakeHeading(LOCTEXT("GuideWhat", "What is this?"))];
	Box->AddSlot().AutoHeight().Padding(0.0f, 2.0f)
	[
		SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(TextColor).Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
		.Text(LOCTEXT("GuideWhatText", "The map shows how likely the towers are to see a target on each patch of ground. A is today's set of towers, B is your proposal: add or remove towers and watch coverage and the safest route change."))
	];

	AddHeading(*Box, LOCTEXT("GuideKeys", "Keys"));
	AddKeyRow(*Box, LOCTEXT("KeyLmb", "Left click"), LOCTEXT("KeyLmbText", "put a tower for B exactly where you click (a hilltop sees most)"));
	AddKeyRow(*Box, LOCTEXT("KeyRmb", "Right click"), LOCTEXT("KeyRmbText", "take the nearest tower (within 100 m) out of B"));
	AddKeyRow(*Box, LOCTEXT("KeyTab", "Tab"), LOCTEXT("KeyTabText", "switch between edit mode (cursor) and look mode (mouse turns the camera)"));
	AddKeyRow(*Box, LOCTEXT("KeyWasd", "W A S D, arrows"), LOCTEXT("KeyWasdText", "fly; hold Shift to fly 5x faster"));
	AddKeyRow(*Box, LOCTEXT("KeyUp", "E / Q"), LOCTEXT("KeyUpText", "up / down (also Space / Ctrl)"));
	AddKeyRow(*Box, LOCTEXT("Key123", "1 / 2 / 3"), LOCTEXT("Key123Text", "show the map of A / of B / the change from A to B"));
	AddKeyRow(*Box, LOCTEXT("KeyC", "C"), LOCTEXT("KeyCText", "compare again (runs by itself at the start and after every edit)"));
	AddKeyRow(*Box, LOCTEXT("KeyR", "R"), LOCTEXT("KeyRText", "reset B to the towers of A"));
	AddKeyRow(*Box, LOCTEXT("KeyH", "H or F1"), LOCTEXT("KeyHText", "hide or show this guide"));
	AddKeyRow(*Box, LOCTEXT("KeyP", "P"), LOCTEXT("KeyPText", "drive a patrol along B's least-visible route; press again to restart"));
	AddKeyRow(*Box, LOCTEXT("KeyF", "F"), LOCTEXT("KeyFText", "follow the patrol with the camera, or fly freely again"));
	AddKeyRow(*Box, LOCTEXT("KeyBrackets", "[ / ]"), LOCTEXT("KeyBracketsText", "play the patrol slower / faster (the result stays the same)"));
	AddKeyRow(*Box, LOCTEXT("KeyV", "V"), LOCTEXT("KeyVText", "change B's weather: clear, haze, night (no thermal sight), fog; every detection range shrinks"));
	AddKeyRow(*Box, LOCTEXT("KeyEsc", "Esc"), LOCTEXT("KeyEscText", "stop Play (in the editor)"));

	AddHeading(*Box, LOCTEXT("GuideColors", "Colours: towers and lines"));
	AddColorRow(*Box, Visualization::Palette::ScenarioA, LOCTEXT("ColorA", "tower of A (B starts with it too); wide line: least-visible route for A"));
	AddColorRow(*Box, Visualization::Palette::ScenarioB, LOCTEXT("ColorB", "tower you added to B; narrow line: least-visible route for B (on top of A's where they agree)"));
	AddColorRow(*Box, Visualization::Palette::AreaFrame, LOCTEXT("ColorFrame", "thin border: the analysed area, 2 x 2 km"));

	AddColorRow(*Box, Visualization::Palette::TrailHidden, LOCTEXT("ColorTrailHidden", "patrol trail: driven without any tower seeing it"));
	AddColorRow(*Box, Visualization::Palette::TrailSeen, LOCTEXT("ColorTrailSeen", "patrol trail: driven in sight; tall red beacon: where it was detected"));

	AddHeading(*Box, LOCTEXT("GuideMaps", "Colours: maps"));
	const Visualization::FViridisColorMap Seen;
	const Visualization::FDivergingColorMap Change;
	AddColorRow(*Box, Seen.Map(1.0), LOCTEXT("MapYellow", "A or B map: almost surely seen"));
	AddColorRow(*Box, Seen.Map(0.5), LOCTEXT("MapGreen", "A or B map: seen about half the time"));
	AddColorRow(*Box, Seen.Map(0.0), LOCTEXT("MapPurple", "A or B map: hidden, behind a ridge or too far away"));
	AddColorRow(*Box, Change.Map(1.0), LOCTEXT("MapRed", "change map: B sees this ground more than A"));
	AddColorRow(*Box, Change.Map(0.0), LOCTEXT("MapBlue", "change map: B sees it less. No tint: no change"));

	AddHeading(*Box, LOCTEXT("GuideTerms", "Numbers and sliders"));
	AddKeyRow(*Box, LOCTEXT("TermCoverage", "Coverage"), LOCTEXT("TermCoverageText", "average chance of being seen over the whole area; higher is better for the towers"));
	AddKeyRow(*Box, LOCTEXT("TermRoute", "Route length"), LOCTEXT("TermRouteText", "the path across the area that is seen least, also avoiding steep slopes"));
	AddKeyRow(*Box, LOCTEXT("TermSight", "Route in sight"), LOCTEXT("TermSightText", "expected metres of that route that the towers see"));
	AddKeyRow(*Box, LOCTEXT("TermRange", "Detection range"), LOCTEXT("TermRangeText", "distance at which a target in plain view is spotted half the time"));
	AddKeyRow(*Box, LOCTEXT("TermAvoid", "Route avoids"), LOCTEXT("TermAvoidText", "0 = shortest way; higher = longer detours to stay hidden"));
	AddKeyRow(*Box, LOCTEXT("TermMeter", "Detection meter"), LOCTEXT("TermMeterText", "fills while towers see the patrol (full after 4 s in plain view), empties slowly out of sight; full = detected"));
	AddGuideRow(*Box, MakeText(LOCTEXT("TermTower", "Towers"), FLinearColor::White, 9, "Bold"),
		LOCTEXT("TermTowerText", "eyes 10 m above the ground; drawn 6x larger than life so you can find them"));

	return MakeCard(
		SNew(SBox).WidthOverride(GuideWidth)
		[
			SNew(SScrollBox)  // small windows: the guide scrolls instead of being cut off
			+ SScrollBox::Slot()[Box]
		]);
}

TSharedRef<SWidget> SWhatIfPanel::MakeResultsTable()
{
	const TSharedRef<SGridPanel> Table = SNew(SGridPanel).FillColumn(0, 1.0f);
	int32 Row = 0;
	const auto AddRow = [&](const FText& Label, TFunction<FString(const FScenarioComparisonSummary&)> A, TFunction<FString(const FScenarioComparisonSummary&)> B)
	{
		const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", 11);
		Table->AddSlot(0, Row).Padding(0.0f, 1.0f)[MakeText(Label)];
		Table->AddSlot(1, Row).Padding(10.0f, 1.0f).HAlign(HAlign_Right)
		[
			SNew(STextBlock).Font(Font).ColorAndOpacity(TextColor).Text_Lambda([this, A]() { return ResultText(A); })
		];
		Table->AddSlot(2, Row).Padding(10.0f, 1.0f, 0.0f, 1.0f).HAlign(HAlign_Right)
		[
			SNew(STextBlock).Font(Font).ColorAndOpacity(TextColor).Text_Lambda([this, B]() { return ResultText(B); })
		];
		++Row;
	};

	Table->AddSlot(1, Row).Padding(10.0f, 0.0f).HAlign(HAlign_Right)[MakeText(LOCTEXT("HeaderA", "A (today)"), FLinearColor(Visualization::Palette::ScenarioA), 11, "Bold")];
	Table->AddSlot(2, Row).Padding(10.0f, 0.0f, 0.0f, 0.0f).HAlign(HAlign_Right)[MakeText(LOCTEXT("HeaderB", "B (yours)"), FLinearColor(Visualization::Palette::ScenarioB), 11, "Bold")];
	++Row;

	using FSummary = FScenarioComparisonSummary;
	AddRow(LOCTEXT("RowTowers", "Towers"),
		[this](const FSummary&) { return FString::FromInt(Comparer->GetScenario(false).Observers.Num()); },
		[this](const FSummary&) { return FString::FromInt(Comparer->GetScenario(true).Observers.Num()); });
	AddRow(LOCTEXT("RowCoverage", "Coverage"),
		[](const FSummary& S) { return FString::Printf(TEXT("%.1f %%"), S.CoverageAPercent); },
		[](const FSummary& S) { return FString::Printf(TEXT("%.1f %%"), S.CoverageBPercent); });
	AddRow(LOCTEXT("RowRoute", "Route length"),
		[](const FSummary& S) { return FString::Printf(TEXT("%.0f m"), S.RouteALengthMeters); },
		[](const FSummary& S) { return FString::Printf(TEXT("%.0f m"), S.RouteBLengthMeters); });
	AddRow(LOCTEXT("RowSight", "Route in sight"),
		[](const FSummary& S) { return FString::Printf(TEXT("%.0f m"), S.RouteAExposedMeters); },
		[](const FSummary& S) { return FString::Printf(TEXT("%.0f m"), S.RouteBExposedMeters); });
	return Table;
}

FText SWhatIfPanel::ResultText(TFunctionRef<FString(const FScenarioComparisonSummary&)> Format) const
{
	return Comparer.IsValid() ? FText::FromString(Format(Comparer->GetSummary())) : LOCTEXT("NoValue", "-");
}

FText SWhatIfPanel::StatusText() const
{
	if (!Comparer.IsValid())
	{
		return LOCTEXT("NoComparer", "No Scenario Comparer in this level.");
	}
	if (Comparer->IsWaitingForTerrain())
	{
		return LOCTEXT("Waiting", "Loading the terrain, then comparing...");
	}
	return FText::FromString(FString::Printf(TEXT("Computed in %.0f ms"), Comparer->GetSummary().ComputeMilliseconds));
}

FText SWhatIfPanel::ViewText() const
{
	if (!Comparer.IsValid())
	{
		return FText::GetEmpty();
	}
	switch (Comparer->GetView())
	{
	case EScenarioView::ScenarioA: return LOCTEXT("MapOfA", "Map: what A sees");
	case EScenarioView::ScenarioB: return LOCTEXT("MapOfB", "Map: what B sees");
	default: return LOCTEXT("MapOfChange", "Map: change from A to B");
	}
}

FText SWhatIfPanel::ModeText() const
{
	return Controller.IsValid() && Controller->IsLookMode()
		? LOCTEXT("LookMode", "Look mode: mouse turns the camera (Tab: edit)")
		: LOCTEXT("EditMode", "Edit mode: click the ground to add a tower (Tab: look)");
}

TSharedRef<SWidget> SWhatIfPanel::MakeSlider(const FText& Label, float Min, float Max, float& Value, TFunction<void(float)> Apply)
{
	float* ValuePtr = &Value;  // member of this widget, outlives the slider
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock).ColorAndOpacity(TextColor).Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
			.Text_Lambda([Label, ValuePtr]()
			{
				return FText::Format(LOCTEXT("SliderLabel", "{0}: {1}"), Label, FText::AsNumber(FMath::RoundToInt(*ValuePtr)));
			})
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 6.0f)
		[
			SNew(SSlider)
			.IsFocusable(false)  // keep the keyboard with the game
			.MinValue(Min)
			.MaxValue(Max)
			.Value_Lambda([ValuePtr]() { return *ValuePtr; })
			.OnValueChanged_Lambda([ValuePtr](float NewValue) { *ValuePtr = NewValue; })
			// Recompute once the user lets go, not on every drag step.
			.OnMouseCaptureEnd_Lambda([ValuePtr, Apply]() { Apply(*ValuePtr); })
		];
}

TSharedRef<SWidget> SWhatIfPanel::MakeButton(const FText& Label, TFunction<void(AGeoSightPlayerController&)> Action)
{
	return SNew(SBox).Padding(FMargin(0.0f, 0.0f, 6.0f, 0.0f))
		[
			SNew(SButton)
			.IsFocusable(false)  // a focused button would swallow the shortcuts
			.OnClicked_Lambda([this, Action]()
			{
				if (Controller.IsValid())
				{
					Action(*Controller);
				}
				return FReply::Handled();
			})
			[
				MakeText(Label, FLinearColor::White, 10, "Bold")
			]
		];
}

bool SWhatIfPanel::IsShowingDifference() const
{
	return Comparer.IsValid() && Comparer->GetView() == EScenarioView::Difference;
}

TSharedRef<SWidget> SWhatIfPanel::MakeScale(const Visualization::IColorMap& ColorMap, const FText& Title, const FText& Low, const FText& Middle, const FText& High) const
{
	// A strip of swatches sampled from the same colour map the overlay mesh uses.
	constexpr int32 Swatches = 35;
	const TSharedRef<SHorizontalBox> Strip = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < Swatches; ++Index)
	{
		Strip->AddSlot().AutoWidth()[MakeSwatch(ColorMap.Map((Index + 0.5) / Swatches), ControlPanelWidth / Swatches, 14.0f)];
	}

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[MakeText(Title)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f)[Strip]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SOverlay)
			+ SOverlay::Slot().HAlign(HAlign_Left)[MakeText(Low, MutedColor, 9)]
			+ SOverlay::Slot().HAlign(HAlign_Center)[MakeText(Middle, MutedColor, 9)]
			+ SOverlay::Slot().HAlign(HAlign_Right)[MakeText(High, MutedColor, 9)]
		];
}

TSharedRef<SWidget> SWhatIfPanel::MakePatrolCard()
{
	using FController = AGeoSightPlayerController;
	const auto MeterColor = [this]()
	{
		const double Level = Patrol.IsValid() ? Patrol->GetStatus().MeterLevel : 0.0;
		return FSlateColor(FLinearColor::LerpUsingHSV(FLinearColor(Visualization::Palette::TrailHidden),
			FLinearColor(Visualization::Palette::TrailSeen), static_cast<float>(Level)));
	};

	return MakeCard(
		SNew(SBox).WidthOverride(ControlPanelWidth)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[MakeHeading(LOCTEXT("PatrolTitle", "Patrol on B's least-visible route"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
			[
				SNew(STextBlock).Text(this, &SWhatIfPanel::PatrolStateText).ColorAndOpacity(TextColor).Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 2.0f)
			[
				MakeText(LOCTEXT("PatrolMeter", "Detection meter (full = detected)"), MutedColor, 9)
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).HeightOverride(16.0f)
				[
					SNew(SProgressBar)
					.Percent_Lambda([this]() { return TOptional<float>(Patrol.IsValid() ? static_cast<float>(Patrol->GetStatus().MeterLevel) : 0.0f); })
					.FillColorAndOpacity_Lambda(MeterColor)
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 0.0f)
			[
				SNew(STextBlock).Text(this, &SWhatIfPanel::PatrolNumbersText).ColorAndOpacity(TextColor).Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 8.0f, 0.0f, 0.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[MakeButton(LOCTEXT("PatrolDrive", "Drive (P)"), [](FController& C) { C.StartPatrol(); })]
				+ SHorizontalBox::Slot().AutoWidth()[MakeButton(LOCTEXT("PatrolFollow", "Follow (F)"), [](FController& C) { C.ToggleFollowPatrol(); })]
				+ SHorizontalBox::Slot().AutoWidth()[MakeButton(LOCTEXT("PatrolSlower", "Slower ([)"), [](FController& C) { C.SlowerPatrol(); })]
				+ SHorizontalBox::Slot().AutoWidth()[MakeButton(LOCTEXT("PatrolFaster", "Faster (])"), [](FController& C) { C.FasterPatrol(); })]
			]
		]);
}

TSharedRef<SWidget> SWhatIfPanel::MakeBanner()
{
	return SNew(SBorder)
		.Visibility_Lambda([this]() { return BannerText().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor_Lambda([this]()
		{
			const bool bDetected = Patrol.IsValid() && Patrol->GetStatus().bDetected;
			return FSlateColor(bDetected ? FLinearColor(0.55f, 0.02f, 0.02f, 0.92f) : FLinearColor(0.02f, 0.35f, 0.12f, 0.92f));
		})
		.Padding(FMargin(28.0f, 10.0f))
		[
			SNew(STextBlock).Text(this, &SWhatIfPanel::BannerText).ColorAndOpacity(FLinearColor::White).Font(FCoreStyle::GetDefaultFontStyle("Bold", 22))
		];
}

FText SWhatIfPanel::PatrolStateText() const
{
	if (!Patrol.IsValid())
	{
		return LOCTEXT("PatrolNone", "No patrol vehicle.");
	}
	const FPatrolStatus Status = Patrol->GetStatus();
	if (!Status.bHasRun)
	{
		return LOCTEXT("PatrolIdle", "Press P to drive the route past B's towers.");
	}
	if (Status.bDetected)
	{
		return FText::Format(LOCTEXT("PatrolDetected", "DETECTED after {0} s, {1} m along"),
			FText::AsNumber(FMath::RoundToInt(Status.DetectedAfterSeconds)), FText::AsNumber(FMath::RoundToInt(Status.DetectedAtMeters)));
	}
	if (Status.bFinished)
	{
		return LOCTEXT("PatrolSafe", "Reached the goal without being detected");
	}
	return Status.TowersInSight > 0
		? FText::Format(LOCTEXT("PatrolInSight", "In sight of {0} of {1} towers"), FText::AsNumber(Status.TowersInSight), FText::AsNumber(Status.Towers))
		: LOCTEXT("PatrolHidden", "Hidden from every tower");
}

FText SWhatIfPanel::PatrolNumbersText() const
{
	if (!Patrol.IsValid())
	{
		return FText::GetEmpty();
	}
	const FPatrolStatus Status = Patrol->GetStatus();
	return FText::FromString(FString::Printf(TEXT("Driven %.0f of %.0f m, %.0f m in sight\nSeen now: %.0f %%    Playback x%s"),
		Status.DistanceMeters, Status.LengthMeters, Status.ExposedMeters, Status.SeenProbability * 100.0,
		*FString::SanitizeFloat(Status.PlaybackSpeed, 0)));
}

FText SWhatIfPanel::BannerText() const
{
	if (!Patrol.IsValid())
	{
		return FText::GetEmpty();
	}
	const FPatrolStatus Status = Patrol->GetStatus();
	if (Status.bDetected)
	{
		return FText::Format(LOCTEXT("BannerDetected", "DETECTED  {0} m along the route"), FText::AsNumber(FMath::RoundToInt(Status.DetectedAtMeters)));
	}
	if (Status.bHasRun && Status.bFinished)
	{
		return LOCTEXT("BannerSafe", "REACHED THE GOAL UNSEEN");
	}
	return FText::GetEmpty();
}

FText SWhatIfPanel::WeatherText() const
{
	if (!Comparer.IsValid())
	{
		return LOCTEXT("NoValue", "-");
	}
	const GeoSight::Detection::EWeather Weather = Comparer->GetScenario(true).Model.ToWeather();
	return FText::Format(LOCTEXT("WeatherFmt", "B: weather {0}, ranges x {1}"),
		FText::FromString(GeoSight::Detection::FWeatherConditions::Name(Weather)),
		FText::AsNumber(GeoSight::Detection::FWeatherConditions::RangeFactor(Weather)));
}

#undef LOCTEXT_NAMESPACE
