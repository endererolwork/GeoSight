// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Patrol/DetectionMeter.h"
#include "Patrol/PointExposure.h"
#include "Patrol/PolylinePath.h"

namespace GeoSight::Terrain { class IHeightField; }

namespace GeoSight::Patrol
{
	struct FPatrolSettings
	{
		double SpeedMetersPerSecond = 12.0;
		FDetectionMeter::FSettings Meter;

		/**
		 * Simulated time advances in steps of exactly this length, whatever the
		 * frame rate, so a run gives the same answer at 30 fps, at 144 fps and
		 * when played faster.
		 */
		double StepSeconds = 0.05;

		/** A segment of the trail counts as "seen" once the seen probability on it reached this. */
		double SeenThreshold = 0.05;
	};

	/** Where and when the target was detected. */
	struct FDetectionEvent
	{
		double ElapsedSeconds = 0.0;
		double DistanceMeters = 0.0;
		FVector PositionMeters = FVector::ZeroVector;
	};

	/** A stretch of the driven trail that was all seen or all unseen, for drawing. */
	struct FTrailRun
	{
		TArray<FVector> PointsMeters;
		bool bSeen = false;
	};

	/**
	 * A target driving along a path at constant speed past a set of observers:
	 * at every step it asks FPointExposureEvaluator how likely it is to be seen
	 * and feeds that into an FDetectionMeter.
	 *
	 * Plain C++ with injected collaborators, so the whole run can be tested on
	 * analytic terrain; the Unreal actor only moves a mesh and draws the result.
	 */
	class GEOSIGHTCORE_API FPatrolSimulation
	{
	public:
		/**
		 * The vehicle drives along the path in plan view and sits on the Terrain (the path's own heights are
		 * only at its corners). The evaluator and the terrain must outlive the simulation.
		 */
		FPatrolSimulation(FPolylinePath InPath, const Terrain::IHeightField& InTerrain, const FPointExposureEvaluator& InEvaluator,
			TArray<FVector> InObserverGroundMeters, const FPatrolSettings& InSettings = FPatrolSettings());

		/** Advances by real (or scaled) time; runs whole fixed steps and keeps the remainder for the next call. */
		void Advance(double DeltaSeconds);

		bool IsFinished() const { return DistanceMeters >= Path.GetLengthMeters(); }
		bool IsDetected() const { return Meter.IsDetected(); }

		const FPolylinePath& GetPath() const { return Path; }
		const TArray<FVector>& GetObserverGroundMeters() const { return ObserverGroundMeters; }
		const FPointExposureEvaluator& GetEvaluator() const { return Evaluator; }

		double GetElapsedSeconds() const { return ElapsedSeconds; }
		double GetDistanceMeters() const { return DistanceMeters; }
		/** On the ground. */
		FVector GetPositionMeters() const { return OnGround(Path.PointAt(DistanceMeters)); }
		FVector GetDirection() const { return Path.DirectionAt(DistanceMeters); }

		/** Exposure at the current position. */
		const FPointExposure& GetExposure() const { return Exposure; }
		double GetMeterLevel() const { return Meter.GetLevel(); }
		const TOptional<FDetectionEvent>& GetDetection() const { return Detection; }

		/** Expected metres driven in sight so far: integral of the seen probability over distance. */
		double GetExposedMeters() const { return ExposedMeters; }

		/** Highest seen probability met on each path segment so far (0 for segments not reached). */
		const TArray<double>& GetSegmentExposure() const { return SegmentExposure; }

		/** The trail from the start to the current position, split where it turns from unseen to seen or back. */
		TArray<FTrailRun> GetTrailRuns() const;

	private:
		void Step();
		void Sample();
		FVector OnGround(const FVector& PointMeters) const;

		FPolylinePath Path;
		const Terrain::IHeightField& Ground;
		const FPointExposureEvaluator& Evaluator;
		TArray<FVector> ObserverGroundMeters;
		FPatrolSettings Settings;

		FDetectionMeter Meter;
		FPointExposure Exposure;
		TOptional<FDetectionEvent> Detection;
		TArray<double> SegmentExposure;

		double PendingSeconds = 0.0;
		double ElapsedSeconds = 0.0;
		double DistanceMeters = 0.0;
		double ExposedMeters = 0.0;
	};
}
