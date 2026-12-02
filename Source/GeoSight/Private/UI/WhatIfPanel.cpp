// Copyright (c) 2026 Ender Erol. MIT License.

#include "UI/WhatIfPanel.h"

#include "Scenario/ScenarioComparer.h"
#include "Styling/CoreStyle.h"
#include "Visualization/ColorMap.h"
#include "UI/GeoSightPlayerController.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "GeoSightWhatIf"

void SWhatIfPanel::Construct(const FArguments& InArgs)
{
	Controller = InArgs._Controller;
	Comparer = InArgs._Comparer;
	if (Comparer.IsValid())
	{
		DetectionRangeMeters = static_cast<float>(Comparer->GetScenario(true).Model.DetectionHalfRangeMeters);
		ExposureWeight = static_cast<float>(Comparer->GetScenario(true).ExposureWeight);
	}

	// The panel spans the viewport; only its children take clicks, the rest go to the game.
	SetVisibility(EVisibility::SelfHitTestInvisible);

	ChildSlot
	.HAlign(HAlign_Left)
	.VAlign(VAlign_Top)
	.Padding(16.0f)
	[
		SNew(SBorder)
		.BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.75f))
		.Padding(12.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("Title", "GeoSight what-if (scenario B)"))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
			[
				SNew(STextBlock)
				.Text(this, &SWhatIfPanel::SummaryText)
				.Font(FCoreStyle::GetDefaultFontStyle("Mono", 10))
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				MakeSlider(LOCTEXT("Range", "B detection range 50 % (m)"), 100.0f, 5000.0f, DetectionRangeMeters,
					[this](float Value) { if (Controller.IsValid()) { Controller->SetDetectionHalfRange(Value); } })
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				MakeSlider(LOCTEXT("Weight", "B route exposure weight"), 0.0f, 50.0f, ExposureWeight,
					[this](float Value) { if (Controller.IsValid()) { Controller->SetExposureWeight(Value); } })
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 8.0f, 0.0f, 0.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[MakeButton(LOCTEXT("Compare", "Compare (C)"), [this]() { if (Controller.IsValid()) { Controller->CompareScenarios(); } })]
				+ SHorizontalBox::Slot().AutoWidth()[MakeButton(LOCTEXT("ViewA", "A (1)"), [this]() { if (Controller.IsValid()) { Controller->ShowScenarioA(); } })]
				+ SHorizontalBox::Slot().AutoWidth()[MakeButton(LOCTEXT("ViewB", "B (2)"), [this]() { if (Controller.IsValid()) { Controller->ShowScenarioB(); } })]
				+ SHorizontalBox::Slot().AutoWidth()[MakeButton(LOCTEXT("ViewDiff", "B - A (3)"), [this]() { if (Controller.IsValid()) { Controller->ShowDifference(); } })]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 10.0f, 0.0f, 0.0f)
			[
				MakeLegend(GeoSight::Visualization::FViridisColorMap(), LOCTEXT("LegendLow", "0 %"),
					LOCTEXT("LegendProbability", "seen probability"), LOCTEXT("LegendHigh", "100 %"), false)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 10.0f, 0.0f, 0.0f)
			[
				MakeLegend(GeoSight::Visualization::FDivergingColorMap(), LOCTEXT("LegendLess", "-100 %"),
					LOCTEXT("LegendDifference", "B - A: seen less / more"), LOCTEXT("LegendMore", "+100 %"), true)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 8.0f, 0.0f, 0.0f)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("Help", "Left click: place post   Right click: remove post   Tab: look / edit"))
				.ColorAndOpacity(FLinearColor(0.7f, 0.7f, 0.7f))
			]
		]
	];
}

FText SWhatIfPanel::SummaryText() const
{
	if (!Comparer.IsValid())
	{
		return LOCTEXT("NoComparer", "No Scenario Comparer in this level.");
	}

	const FScenarioComparisonSummary& Summary = Comparer->GetSummary();
	const TCHAR* ViewName = Comparer->GetView() == EScenarioView::ScenarioA ? TEXT("A")
		: Comparer->GetView() == EScenarioView::ScenarioB ? TEXT("B") : TEXT("B - A");
	return FText::FromString(FString::Printf(
		TEXT("            A          B\n")
		TEXT("posts       %-10d %d\n")
		TEXT("coverage    %-10s %.1f %%\n")
		TEXT("route       %-10s %.0f m\n")
		TEXT("in sight    %-10s %.0f m\n")
		TEXT("view: %s   last run: %.0f ms, %d rows%s"),
		Comparer->GetScenario(false).Observers.Num(), Comparer->GetScenario(true).Observers.Num(),
		*FString::Printf(TEXT("%.1f %%"), Summary.CoverageAPercent), Summary.CoverageBPercent,
		*FString::Printf(TEXT("%.0f m"), Summary.RouteALengthMeters), Summary.RouteBLengthMeters,
		*FString::Printf(TEXT("%.0f m"), Summary.RouteAExposedMeters), Summary.RouteBExposedMeters,
		ViewName, Summary.ComputeMilliseconds, Summary.RowsEstimated,
		Summary.TerrainMisses > 0 ? TEXT("  (terrain still loading)") : TEXT("")));
}

TSharedRef<SWidget> SWhatIfPanel::MakeSlider(const FText& Label, float Min, float Max, float& Value, TFunction<void(float)> Apply)
{
	float* ValuePtr = &Value;  // member of this widget, outlives the slider
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock).Text_Lambda([Label, ValuePtr]()
			{
				return FText::Format(LOCTEXT("SliderLabel", "{0}: {1}"), Label, FText::AsNumber(FMath::RoundToInt(*ValuePtr)));
			})
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 6.0f)
		[
			SNew(SBox).WidthOverride(320.0f)
			[
				SNew(SSlider)
				.MinValue(Min)
				.MaxValue(Max)
				.Value_Lambda([ValuePtr]() { return *ValuePtr; })
				.OnValueChanged_Lambda([ValuePtr](float NewValue) { *ValuePtr = NewValue; })
				// Recompute once the user lets go, not on every drag step.
				.OnMouseCaptureEnd_Lambda([ValuePtr, Apply]() { Apply(*ValuePtr); })
			]
		];
}

TSharedRef<SWidget> SWhatIfPanel::MakeButton(const FText& Label, TFunction<void()> Action)
{
	return SNew(SBox).Padding(FMargin(0.0f, 0.0f, 6.0f, 0.0f))
		[
			SNew(SButton)
			.Text(Label)
			.OnClicked_Lambda([Action]() { Action(); return FReply::Handled(); })
		];
}

bool SWhatIfPanel::IsShowingDifference() const
{
	return Comparer.IsValid() && Comparer->GetView() == EScenarioView::Difference;
}

TSharedRef<SWidget> SWhatIfPanel::MakeLegend(const GeoSight::Visualization::IColorMap& ColorMap, const FText& Low, const FText& Title, const FText& High, bool bDifference)
{
	// A strip of swatches sampled from the same colour map the overlay mesh uses.
	constexpr int32 Swatches = 32;
	constexpr float SwatchWidth = 10.0f;
	TSharedRef<SHorizontalBox> Strip = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < Swatches; ++Index)
	{
		const double Value = (Index + 0.5) / Swatches;
		Strip->AddSlot().AutoWidth()
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(ColorMap.Map(Value)))
			.Padding(0.0f)
			[
				SNew(SBox).WidthOverride(SwatchWidth).HeightOverride(12.0f)
			]
		];
	}

	return SNew(SVerticalBox)
		.Visibility_Lambda([this, bDifference]()
		{
			return IsShowingDifference() == bDifference ? EVisibility::Visible : EVisibility::Collapsed;
		})
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock).Text(Title).ColorAndOpacity(FLinearColor(0.85f, 0.85f, 0.85f))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f)
		[
			Strip
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).WidthOverride(Swatches * SwatchWidth)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f)[SNew(STextBlock).Text(Low)]
				+ SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).Text(High)]
			]
		];
}

#undef LOCTEXT_NAMESPACE
