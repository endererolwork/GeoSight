// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Visibility/ILineOfSightQuery.h"

namespace GeoSight::Visibility
{
	/**
	 * Earth curvature and atmospheric refraction for long sight lines, with the
	 * usual "effective Earth radius" model from surveying and radar:
	 *
	 *     drop(d) = d^2 / (2 R)        the ground falls away below a flat plane
	 *     bend(d) = k d^2 / (2 R)      refraction bends the ray back down, k ~ 0.13
	 *
	 * Together: d^2 / (2 R_eff) with R_eff = R / (1 - k), about 7,300 km.
	 * At 10 km that is 6.8 m, at 2 km only 0.27 m.
	 *
	 * Which terms apply depends on the terrain the line is traced against:
	 *  - a flat analytic height field has no curvature, so it needs both;
	 *  - Cesium terrain in Unreal is already a curved globe (the level is a
	 *    tangent plane at the georeference origin and the tiles fall away below
	 *    it), so the drop is already in the geometry. Adding it again would
	 *    count curvature twice; only refraction is added there.
	 */
	struct FEarthCurvatureModel
	{
		static constexpr double EarthRadiusMeters = 6371000.0;
		static constexpr double StandardRefractionCoefficient = 0.13;

		/** k: share of the curvature that refraction cancels. 0 = no atmosphere. */
		double RefractionCoefficient = StandardRefractionCoefficient;

		/** True when the terrain itself is curved (Cesium): then only refraction is modelled. */
		bool bTerrainIsCurved = false;

		/** Curvature and refraction, for flat (analytic) terrain. */
		static FEarthCurvatureModel ForFlatTerrain(double K = StandardRefractionCoefficient)
		{
			return FEarthCurvatureModel{K, false};
		}

		/** Refraction only, for terrain that is already curved (Cesium). */
		static FEarthCurvatureModel ForCurvedTerrain(double K = StandardRefractionCoefficient)
		{
			return FEarthCurvatureModel{K, true};
		}

		/** No correction at all: the straight line of the plain query. */
		static FEarthCurvatureModel None()
		{
			return FEarthCurvatureModel{0.0, true};
		}

		/**
		 * How far a target at horizontal distance d appears lowered, in metres,
		 * relative to the plain query's frame. Negative when only refraction
		 * applies (the target appears raised).
		 */
		double ApparentDropMeters(double HorizontalDistanceMeters) const
		{
			const double Geometric = bTerrainIsCurved ? 0.0 : 1.0;
			return (Geometric - RefractionCoefficient) * FMath::Square(HorizontalDistanceMeters) / (2.0 * EarthRadiusMeters);
		}
	};

	/**
	 * Decorator over any ILineOfSightQuery that bends the sight line by an
	 * FEarthCurvatureModel. The terrain stays as it is; the ray sags instead:
	 *
	 *     P(a) = lerp(From, To, a) - a (1 - a) * drop(D) * Z,   a in [0, 1]
	 *
	 * which is the same test as lowering the terrain by drop(d) seen from the
	 * observer. The curve is traced as straight chords through the wrapped
	 * query, so it works for the analytic ray march and the world trace alike.
	 * Both endpoints stay where they are, and a line shorter than one chord is
	 * passed through unchanged.
	 */
	class GEOSIGHTCORE_API FEarthCurvatureLineOfSightQuery final : public ILineOfSightQuery
	{
	public:
		/** Chords this long sag by under 2 mm from the true curve. */
		static constexpr double DefaultChordMeters = 250.0;

		/** The wrapped query must outlive this one. */
		FEarthCurvatureLineOfSightQuery(const ILineOfSightQuery& InInner, const FEarthCurvatureModel& InModel,
			double InChordMeters = DefaultChordMeters);

		virtual FLineOfSightResult Trace(const FVector& FromMeters, const FVector& ToMeters) const override;

		const FEarthCurvatureModel& GetModel() const { return Model; }

	private:
		const ILineOfSightQuery& Inner;
		FEarthCurvatureModel Model;
		double ChordMeters;
	};
}
