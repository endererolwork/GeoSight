// Copyright (c) 2026 Ender Erol. MIT License.

#include "Patrol/PatrolSimulation.h"

#include "Terrain/IHeightField.h"

namespace GeoSight::Patrol
{
	FPatrolSimulation::FPatrolSimulation(FPolylinePath InPath, const Terrain::IHeightField& InTerrain, const FPointExposureEvaluator& InEvaluator,
		TArray<FVector> InObserverGroundMeters, const FPatrolSettings& InSettings)
		: Path(MoveTemp(InPath))
		, Ground(InTerrain)
		, Evaluator(InEvaluator)
		, ObserverGroundMeters(MoveTemp(InObserverGroundMeters))
		, Settings(InSettings)
		, Meter(InSettings.Meter)
	{
		check(Settings.SpeedMetersPerSecond > 0.0);
		check(Settings.StepSeconds > 0.0);
		SegmentExposure.Init(0.0, Path.NumSegments());
		Sample();  // exposure at the start, before the first step
	}

	void FPatrolSimulation::Advance(double DeltaSeconds)
	{
		PendingSeconds += FMath::Max(0.0, DeltaSeconds);
		while (PendingSeconds >= Settings.StepSeconds && !IsFinished())
		{
			PendingSeconds -= Settings.StepSeconds;
			Step();
		}
		if (IsFinished())
		{
			PendingSeconds = 0.0;
		}
	}

	void FPatrolSimulation::Step()
	{
		const double Dt = Settings.StepSeconds;
		const double Before = Exposure.SeenProbability;
		const double StepMeters = FMath::Min(Settings.SpeedMetersPerSecond * Dt, Path.GetLengthMeters() - DistanceMeters);

		DistanceMeters += StepMeters;
		ElapsedSeconds += Dt;
		Sample();

		// Trapezoid rule, like the planner's "route in sight", so the two numbers compare.
		ExposedMeters += StepMeters * 0.5 * (Before + Exposure.SeenProbability);
		if (Meter.Update(Exposure.SeenProbability, Dt))
		{
			Detection = FDetectionEvent{ElapsedSeconds, DistanceMeters, GetPositionMeters()};
		}
	}

	void FPatrolSimulation::Sample()
	{
		Exposure = Evaluator.Evaluate(GetPositionMeters(), ObserverGroundMeters);
		const int32 Segment = Path.SegmentAt(DistanceMeters);
		if (SegmentExposure.IsValidIndex(Segment))
		{
			SegmentExposure[Segment] = FMath::Max(SegmentExposure[Segment], Exposure.SeenProbability);
		}
	}

	FVector FPatrolSimulation::OnGround(const FVector& PointMeters) const
	{
		return FVector(PointMeters.X, PointMeters.Y, Ground.HeightAt(PointMeters.X, PointMeters.Y));
	}

	TArray<FTrailRun> FPatrolSimulation::GetTrailRuns() const
	{
		TArray<FTrailRun> Runs;
		const int32 Current = Path.SegmentAt(DistanceMeters);
		if (Current == INDEX_NONE)
		{
			return Runs;
		}

		const TArray<FVector>& Points = Path.GetPoints();
		for (int32 Segment = 0; Segment <= Current; ++Segment)
		{
			const bool bSeen = SegmentExposure[Segment] >= Settings.SeenThreshold;
			const FVector End = Segment == Current ? GetPositionMeters() : Points[Segment + 1];
			if (Runs.Num() == 0 || Runs.Last().bSeen != bSeen)
			{
				FTrailRun& Run = Runs.AddDefaulted_GetRef();
				Run.bSeen = bSeen;
				Run.PointsMeters.Add(Points[Segment]);  // runs share their joint, so the trail has no gaps
			}
			Runs.Last().PointsMeters.Add(End);
		}
		return Runs;
	}
}
