// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Visibility/SightLine.h"

struct FRandomStream;

namespace GeoSight::Grid { class FAreaGrid; }
namespace GeoSight::Terrain { class IHeightField; }
namespace GeoSight::Sampling { class ICellSampler; }
namespace GeoSight::Detection { class IDetectionModel; }

namespace GeoSight::Visibility
{
	class ILineOfSightQuery;

	/** Observer uncertainty, applied independently to every sample (Gaussian, 1 sigma). */
	struct FSensorNoise
	{
		double PositionSigmaMeters = 0.0;   // horizontal GPS error, per axis
		double EyeHeightSigmaMeters = 0.0;  // posture / mast height variation
	};

	struct FMonteCarloSettings
	{
		int32 SamplesPerCell = 16;
		int32 Seed = 1;
		FSightHeights Heights;
		FSensorNoise Noise;

		/**
		 * Evaluate cells on worker threads. Results do not depend on it: every
		 * cell owns a random stream seeded from (Seed, cell index).
		 * Only enable it when the line-of-sight query and height field are
		 * thread-safe for reads (true for the analytic height field).
		 */
		bool bParallel = false;
	};

	/** Estimated probability that the observer sees a target in one cell. */
	struct FCellVisibility
	{
		double Probability = 0.0;
		double StandardError = 0.0;  // of the mean; shrinks like 1 / sqrt(samples)
	};

	/**
	 * Monte Carlo visibility: for every grid cell, draw target points inside it
	 * (ICellSampler), perturb the observer (FSensorNoise), test line of sight
	 * (ILineOfSightQuery) and weight each hit by the detection probability
	 * at that range (IDetectionModel):
	 *
	 *     P(cell) = mean_i( LOS_i * Pd(r_i) ),   SE = stddev / sqrt(n)
	 *
	 * Observer and targets stand on the terrain given by IHeightField.
	 * All collaborators are injected and must outlive the estimator.
	 */
	class GEOSIGHTCORE_API FMonteCarloVisibilityEstimator
	{
	public:
		FMonteCarloVisibilityEstimator(
			const ILineOfSightQuery& InLineOfSight,
			const Terrain::IHeightField& InTerrain,
			const Sampling::ICellSampler& InSampler,
			const Detection::IDetectionModel& InDetection);

		/** One result per grid cell, in grid index order. */
		TArray<FCellVisibility> Estimate(const Grid::FAreaGrid& Grid, const FVector2D& ObserverMeters,
			const FMonteCarloSettings& Settings) const;

	private:
		FCellVisibility EstimateCell(const Grid::FAreaGrid& Grid, int32 CellIndex, const FVector2D& ObserverMeters,
			const FMonteCarloSettings& Settings) const;

		FVector OnGround(const FVector2D& PointMeters) const;

		static double Gaussian(FRandomStream& Random, double Sigma);

		const ILineOfSightQuery& LineOfSight;
		const Terrain::IHeightField& HeightField;
		const Sampling::ICellSampler& Sampler;
		const Detection::IDetectionModel& DetectionModel;
	};
}
