// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Visualization/HeatmapMeshBuilder.h"

namespace GeoSight::Visualization
{
	/** Simple vertex-coloured meshes for the patrol: the vehicle, sight lines and the "detected here" beacon. */
	class GEOSIGHTCORE_API FPatrolMeshBuilder
	{
	public:
		/** Real size of the vehicle, metres: a light patrol truck. */
		static constexpr double VehicleLengthMeters = 5.5;
		static constexpr double VehicleWidthMeters = 2.4;
		static constexpr double VehicleHeightMeters = 2.5;

		/**
		 * Vehicle standing on GroundMeters and facing Direction (only its heading is used):
		 * a body in the accent colour and a darker cab at the front.
		 */
		static void AppendVehicle(FHeatmapMesh& Mesh, const FVector& GroundMeters, const FVector& Direction,
			const FColor& Accent, double Scale = 1.0);

		/** Square beam from one point to another (any slope), e.g. a sight line that stays visible from every side. */
		static void AppendBeam(FHeatmapMesh& Mesh, const FVector& FromMeters, const FVector& ToMeters, const FColor& Color,
			double HalfWidthMeters);

		/** Square column from GroundMeters up to HeightMeters with a wider cap on top. */
		static void AppendBeacon(FHeatmapMesh& Mesh, const FVector& GroundMeters, const FColor& Color,
			double HeightMeters, double HalfWidthMeters);
	};
}
