// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

namespace GeoSight::Visualization { class IColorMap; }

class AGeoSightPlayerController;
class AScenarioComparer;

/**
 * Play-mode what-if panel (Slate, C++ only): live summary of scenarios A and
 * B, sliders for B's detection range and route exposure weight, and buttons
 * to compare and to switch the overlay. All actions go through the player
 * controller, which owns the editing logic. A colour legend below the
 * buttons matches the overlay that is shown (probability or B - A).
 */
class SWhatIfPanel final : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SWhatIfPanel) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AGeoSightPlayerController>, Controller)
		SLATE_ARGUMENT(TWeakObjectPtr<AScenarioComparer>, Comparer)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FText SummaryText() const;
	TSharedRef<SWidget> MakeSlider(const FText& Label, float Min, float Max, float& Value, TFunction<void(float)> Apply);
	TSharedRef<SWidget> MakeButton(const FText& Label, TFunction<void()> Action);
	TSharedRef<SWidget> MakeLegend(const GeoSight::Visualization::IColorMap& ColorMap, const FText& Low, const FText& Title, const FText& High, bool bDifference);
	bool IsShowingDifference() const;

	TWeakObjectPtr<AGeoSightPlayerController> Controller;
	TWeakObjectPtr<AScenarioComparer> Comparer;
	float DetectionRangeMeters = 1500.0f;
	float ExposureWeight = 10.0f;
};
