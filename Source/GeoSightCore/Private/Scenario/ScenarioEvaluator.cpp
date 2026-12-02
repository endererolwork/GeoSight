// Copyright (c) 2026 Ender Erol. MIT License.

#include "Scenario/ScenarioEvaluator.h"

#include "Placement/CoverageMatrix.h"
#include "Placement/CoverageObjective.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Routing/AStarPathfinder.h"
#include "Routing/GridRouteGraph.h"
#include "Scenario/VisibilityRowCache.h"

namespace GeoSight::Scenario
{
	FScenarioResult FScenarioEvaluator::Evaluate(FVisibilityRowCache& Cache, TConstArrayView<FVector2D> ObserversMeters,
		TConstArrayView<double> CellHeightsMeters, const FRouteRequest* Route)
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(GeoSight_ScenarioEvaluate);

		const Grid::FAreaGrid& AreaGrid = Cache.GetGrid();
		Cache.Retain(ObserversMeters);

		// Same formula as observer placement: every observer is "chosen".
		Placement::FCoverageMatrix Matrix(ObserversMeters.Num(), AreaGrid.Num());
		TArray<int32> All;
		for (int32 Observer = 0; Observer < ObserversMeters.Num(); ++Observer)
		{
			const TArray<double>& Row = Cache.GetRow(ObserversMeters[Observer]);
			for (int32 Cell = 0; Cell < Row.Num(); ++Cell)
			{
				Matrix.Set(Observer, Cell, Row[Cell]);
			}
			All.Add(Observer);
		}
		const Placement::FCoverageObjective Objective(Matrix);

		FScenarioResult Result;
		Result.SeenProbability = Objective.CombinedProbability(All);
		Result.CoverageFraction = Objective.EvaluateFraction(All);

		if (Route)
		{
			check(CellHeightsMeters.Num() == AreaGrid.Num());
			const Routing::FExposureRouteCostModel CostModel(Route->Weights);
			const Routing::FGridRouteGraph Graph(AreaGrid, TArray<double>(CellHeightsMeters), Result.SeenProbability, CostModel);
			const Routing::FAStarPathfinder AStar;
			Result.Route = Routing::FLeastVisibleRoutePlanner(Graph, AStar).Plan(Route->StartMeters, Route->GoalMeters);
			Result.bHasRoute = true;
		}
		return Result;
	}

	FScenarioComparison FScenarioEvaluator::Compare(const FScenarioResult& A, const FScenarioResult& B)
	{
		check(A.SeenProbability.Num() == B.SeenProbability.Num());

		FScenarioComparison Comparison;
		Comparison.CoverageDelta = B.CoverageFraction - A.CoverageFraction;
		if (A.bHasRoute && B.bHasRoute && A.Route.Path.bFound && B.Route.Path.bFound)
		{
			Comparison.RouteExposedMetersDelta = B.Route.Evaluation.ExposedMeters - A.Route.Evaluation.ExposedMeters;
			Comparison.RouteLengthMetersDelta = B.Route.Evaluation.LengthMeters - A.Route.Evaluation.LengthMeters;
		}

		Comparison.SeenDifference.SetNumUninitialized(A.SeenProbability.Num());
		for (int32 Cell = 0; Cell < A.SeenProbability.Num(); ++Cell)
		{
			Comparison.SeenDifference[Cell] = B.SeenProbability[Cell] - A.SeenProbability[Cell];
		}
		return Comparison;
	}
}
