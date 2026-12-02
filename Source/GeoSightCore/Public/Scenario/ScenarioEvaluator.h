// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Routing/ExposureRouteCostModel.h"
#include "Routing/LeastVisibleRoutePlanner.h"

namespace GeoSight::Scenario
{
	class FVisibilityRowCache;

	/** Optional route leg of a scenario. */
	struct FRouteRequest
	{
		FVector2D StartMeters = FVector2D::ZeroVector;
		FVector2D GoalMeters = FVector2D::ZeroVector;
		Routing::FExposureRouteCostModel::FWeights Weights;
	};

	/** Everything a what-if scenario answers. */
	struct FScenarioResult
	{
		/** Per cell: probability that at least one observer sees it. */
		TArray<double> SeenProbability;
		/** Mean of SeenProbability: expected share of the area in view. */
		double CoverageFraction = 0.0;
		bool bHasRoute = false;
		Routing::FRoutePlan Route;
	};

	/** B minus A, so positive numbers mean "B sees more / B's route is more exposed". */
	struct FScenarioComparison
	{
		double CoverageDelta = 0.0;
		double RouteExposedMetersDelta = 0.0;
		double RouteLengthMetersDelta = 0.0;
		/** Per cell, in [-1, 1]. */
		TArray<double> SeenDifference;
	};

	/**
	 * Evaluates one scenario (a set of observers, optionally a route) on a
	 * row cache, and compares two results. The cache makes repeated
	 * evaluation after small edits cheap.
	 */
	class GEOSIGHTCORE_API FScenarioEvaluator
	{
	public:
		/** CellHeightsMeters (one per grid cell) are only used for the route. */
		static FScenarioResult Evaluate(FVisibilityRowCache& Cache, TConstArrayView<FVector2D> ObserversMeters,
			TConstArrayView<double> CellHeightsMeters, const FRouteRequest* Route);

		static FScenarioComparison Compare(const FScenarioResult& A, const FScenarioResult& B);
	};
}
