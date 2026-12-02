// Copyright (c) 2026 Ender Erol. MIT License.

#include "Visibility/MonteCarloVisibilityEstimator.h"

#include "Async/ParallelFor.h"
#include "Detection/IDetectionModel.h"
#include "Grid/AreaGrid.h"
#include "Math/RandomStream.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Sampling/ICellSampler.h"
#include "Terrain/IHeightField.h"
#include "Visibility/LineOfSightService.h"

namespace GeoSight::Visibility
{
	FMonteCarloVisibilityEstimator::FMonteCarloVisibilityEstimator(
		const ILineOfSightQuery& InLineOfSight,
		const Terrain::IHeightField& InTerrain,
		const Sampling::ICellSampler& InSampler,
		const Detection::IDetectionModel& InDetection)
		: LineOfSight(InLineOfSight)
		, HeightField(InTerrain)
		, Sampler(InSampler)
		, DetectionModel(InDetection)
	{
	}

	TArray<FCellVisibility> FMonteCarloVisibilityEstimator::Estimate(
		const Grid::FAreaGrid& Grid, const FVector2D& ObserverMeters, const FMonteCarloSettings& Settings) const
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(GeoSight_MonteCarloVisibility);
		check(Settings.SamplesPerCell > 0);

		TArray<FCellVisibility> Result;
		Result.SetNum(Grid.Num());

		const EParallelForFlags Flags = Settings.bParallel ? EParallelForFlags::None : EParallelForFlags::ForceSingleThread;
		ParallelFor(Grid.Num(), [&](int32 CellIndex)
		{
			Result[CellIndex] = EstimateCell(Grid, CellIndex, ObserverMeters, Settings);
		}, Flags);

		return Result;
	}

	FCellVisibility FMonteCarloVisibilityEstimator::EstimateCell(
		const Grid::FAreaGrid& Grid, int32 CellIndex, const FVector2D& ObserverMeters, const FMonteCarloSettings& Settings) const
	{
		// Per-cell stream: identical results whatever the thread scheduling.
		FRandomStream Random(static_cast<int32>(HashCombine(GetTypeHash(Settings.Seed), GetTypeHash(CellIndex))));

		TArray<FVector2D> Targets;
		Sampler.Sample(Grid.GetCellMinMeters(CellIndex), Grid.GetCellSizeMeters(), Settings.SamplesPerCell, Random, Targets);

		const FLineOfSightService Service(LineOfSight);
		double Sum = 0.0;
		double SumOfSquares = 0.0;

		for (const FVector2D& TargetXY : Targets)
		{
			const FVector2D ObserverXY = ObserverMeters + FVector2D(
				Gaussian(Random, Settings.Noise.PositionSigmaMeters),
				Gaussian(Random, Settings.Noise.PositionSigmaMeters));

			FSightHeights Heights = Settings.Heights;
			Heights.ObserverEyeMeters = FMath::Max(0.0, Heights.ObserverEyeMeters + Gaussian(Random, Settings.Noise.EyeHeightSigmaMeters));

			const FSightLine SightLine(OnGround(ObserverXY), OnGround(TargetXY), Heights);
			const double Value = Service.Evaluate(SightLine).IsVisible()
				? DetectionModel.Probability(SightLine.GetLengthMeters())
				: 0.0;

			Sum += Value;
			SumOfSquares += Value * Value;
		}

		const double Count = Targets.Num();
		const double Mean = Sum / Count;
		const double Variance = Count > 1.0 ? FMath::Max(0.0, (SumOfSquares - Count * Mean * Mean) / (Count - 1.0)) : 0.0;

		return FCellVisibility{Mean, FMath::Sqrt(Variance / Count)};
	}

	FVector FMonteCarloVisibilityEstimator::OnGround(const FVector2D& PointMeters) const
	{
		return FVector(PointMeters.X, PointMeters.Y, HeightField.HeightAt(PointMeters.X, PointMeters.Y));
	}

	double FMonteCarloVisibilityEstimator::Gaussian(FRandomStream& Random, double Sigma)
	{
		if (Sigma <= 0.0)
		{
			return 0.0;
		}

		// Box-Muller transform; 1 - U keeps the logarithm finite.
		const double U1 = 1.0 - Random.GetFraction();
		const double U2 = Random.GetFraction();
		return Sigma * FMath::Sqrt(-2.0 * FMath::Loge(U1)) * FMath::Cos(UE_DOUBLE_TWO_PI * U2);
	}
}
