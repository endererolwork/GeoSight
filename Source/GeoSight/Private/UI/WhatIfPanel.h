// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

namespace GeoSight::Visualization { class IColorMap; }

class AGeoSightPlayerController;
class APatrolVehicle;
class AScenarioComparer;
class SVerticalBox;
struct FScenarioComparisonSummary;

/**
 * Play-mode what-if UI (Slate, C++ only).
 *
 * Left: the results of scenarios A and B, sliders for B's detection range and
 * route exposure weight, buttons, and the colour scale of the shown map.
 * Below it: the patrol card (P), with the detection meter; a banner at the top
 * centre announces the detection or a safe arrival, readable in a video.
 * Right: the guide, open by default and toggled with H or F1: every key, every
 * colour and the meaning of the numbers.
 *
 * All actions go through the player controller, which owns the editing logic.
 */
class SWhatIfPanel final : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SWhatIfPanel) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AGeoSightPlayerController>, Controller)
		SLATE_ARGUMENT(TWeakObjectPtr<AScenarioComparer>, Comparer)
		SLATE_ARGUMENT(TWeakObjectPtr<APatrolVehicle>, Patrol)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	void ToggleHelp() { bHelpVisible = !bHelpVisible; }

private:
	TSharedRef<SWidget> MakeControlPanel();
	TSharedRef<SWidget> MakeGuide();
	TSharedRef<SWidget> MakePatrolCard();
	TSharedRef<SWidget> MakeBanner();

	// Building blocks
	TSharedRef<SWidget> MakeResultsTable();
	TSharedRef<SWidget> MakeSlider(const FText& Label, float Min, float Max, float& Value, TFunction<void(float)> Apply);
	TSharedRef<SWidget> MakeButton(const FText& Label, TFunction<void(AGeoSightPlayerController&)> Action);
	TSharedRef<SWidget> MakeScale(const GeoSight::Visualization::IColorMap& ColorMap, const FText& Title, const FText& Low, const FText& Middle, const FText& High) const;

	// Live text
	FText StatusText() const;
	FText ViewText() const;
	FText ModeText() const;
	FText ResultText(TFunctionRef<FString(const FScenarioComparisonSummary&)> Format) const;

	FText PatrolStateText() const;
	FText PatrolNumbersText() const;
	FText BannerText() const;
	FText WeatherText() const;

	bool IsShowingDifference() const;

	TWeakObjectPtr<AGeoSightPlayerController> Controller;
	TWeakObjectPtr<AScenarioComparer> Comparer;
	TWeakObjectPtr<APatrolVehicle> Patrol;
	float DetectionRangeMeters = 1500.0f;
	float ExposureWeight = 10.0f;
	bool bHelpVisible = true;
};
