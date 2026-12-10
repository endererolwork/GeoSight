// Copyright (c) 2026 Ender Erol. MIT License.

#include "Visualization/PatrolMeshBuilder.h"

namespace GeoSight::Visualization
{
	namespace
	{
		const FColor Cab(30, 34, 40);
		const FColor Wheels(15, 15, 15);

		/** Writes boxes into a mesh in a frame given by an origin, a heading and a uniform scale. */
		class FBoxWriter
		{
		public:
			/** Level frame: X along the heading (only its horizontal part counts), Z straight up. */
			FBoxWriter(FHeatmapMesh& InMesh, const FVector& InOrigin, const FVector& Heading, double InScale)
				: Mesh(InMesh), Origin(InOrigin), Scale(InScale)
			{
				const FVector2D Flat = FVector2D(Heading).GetSafeNormal();
				Forward = Flat.IsNearlyZero() ? FVector::ForwardVector : FVector(Flat, 0.0);
				Right = FVector(-Forward.Y, Forward.X, 0.0);
				Up = FVector::UpVector;
			}

			/** Tilted frame: X along Direction (any slope), Y level, Z completing the right-handed set. */
			static FBoxWriter Along(FHeatmapMesh& InMesh, const FVector& InOrigin, const FVector& Direction)
			{
				FBoxWriter Writer(InMesh, InOrigin, Direction, 1.0);
				const FVector Axis = Direction.GetSafeNormal();
				if (!Axis.IsZero() && FMath::Abs(Axis.Z) < 0.999)
				{
					Writer.Forward = Axis;
					Writer.Right = FVector::CrossProduct(FVector::UpVector, Axis).GetSafeNormal();
					Writer.Up = FVector::CrossProduct(Axis, Writer.Right);
				}
				return Writer;
			}

			/** Box in local coordinates: X forward, Y right, Z up; Min and Max corners. */
			void Add(const FVector& Min, const FVector& Max, const FColor& Color)
			{
				FVector C[8];
				for (int32 Corner = 0; Corner < 8; ++Corner)
				{
					const FVector Local(Corner & 1 ? Max.X : Min.X, Corner & 2 ? Max.Y : Min.Y, Corner & 4 ? Max.Z : Min.Z);
					C[Corner] = Origin + (Forward * Local.X + Right * Local.Y + Up * Local.Z) * Scale;
				}
				AddQuad(C[0], C[2], C[3], C[1], Color);  // bottom
				AddQuad(C[4], C[5], C[7], C[6], Color);  // top
				AddQuad(C[0], C[1], C[5], C[4], Color);
				AddQuad(C[1], C[3], C[7], C[5], Color);
				AddQuad(C[3], C[2], C[6], C[7], Color);
				AddQuad(C[2], C[0], C[4], C[6], Color);
			}

		private:
			void AddQuad(const FVector& P0, const FVector& P1, const FVector& P2, const FVector& P3, const FColor& Color)
			{
				const FVector Normal = FVector::CrossProduct(P1 - P0, P3 - P0).GetSafeNormal();
				const int32 First = Mesh.VerticesMeters.Num();
				for (const FVector& Point : {P0, P1, P2, P3})
				{
					Mesh.VerticesMeters.Add(Point);
					Mesh.Normals.Add(Normal);
					Mesh.Colors.Add(Color);
				}
				// Same winding as FTowerMeshBuilder: corners are ordered so the normal points outwards.
				Mesh.Triangles.Append({First, First + 2, First + 1, First, First + 3, First + 2});
			}

			FHeatmapMesh& Mesh;
			FVector Origin;
			FVector Forward;
			FVector Right;
			FVector Up;
			double Scale;
		};
	}

	void FPatrolMeshBuilder::AppendVehicle(FHeatmapMesh& Mesh, const FVector& GroundMeters, const FVector& Direction,
		const FColor& Accent, double Scale)
	{
		check(Scale > 0.0);
		FBoxWriter Writer(Mesh, GroundMeters, Direction, Scale);
		const double HalfLength = VehicleLengthMeters * 0.5;
		const double HalfWidth = VehicleWidthMeters * 0.5;
		constexpr double Clearance = 0.5;

		// Wheels, chassis with the load bed, cab at the front (+X).
		for (const double X : {-HalfLength * 0.6, HalfLength * 0.6})
		{
			Writer.Add(FVector(X - 0.45, -HalfWidth - 0.05, 0.0), FVector(X + 0.45, HalfWidth + 0.05, Clearance + 0.3), Wheels);
		}
		Writer.Add(FVector(-HalfLength, -HalfWidth, Clearance), FVector(HalfLength, HalfWidth, 1.4), Accent);
		Writer.Add(FVector(HalfLength * 0.15, -HalfWidth * 0.95, 1.4), FVector(HalfLength * 0.9, HalfWidth * 0.95, VehicleHeightMeters), Cab);
	}

	void FPatrolMeshBuilder::AppendBeam(FHeatmapMesh& Mesh, const FVector& FromMeters, const FVector& ToMeters, const FColor& Color,
		double HalfWidthMeters)
	{
		check(HalfWidthMeters > 0.0);
		const double Length = FVector::Distance(FromMeters, ToMeters);
		FBoxWriter Writer = FBoxWriter::Along(Mesh, FromMeters, ToMeters - FromMeters);
		Writer.Add(FVector(0.0, -HalfWidthMeters, -HalfWidthMeters), FVector(Length, HalfWidthMeters, HalfWidthMeters), Color);
	}

	void FPatrolMeshBuilder::AppendBeacon(FHeatmapMesh& Mesh, const FVector& GroundMeters, const FColor& Color,
		double HeightMeters, double HalfWidthMeters)
	{
		check(HeightMeters > 0.0 && HalfWidthMeters > 0.0);
		FBoxWriter Writer(Mesh, GroundMeters, FVector::ForwardVector, 1.0);
		const double Cap = HalfWidthMeters * 3.0;
		Writer.Add(FVector(-HalfWidthMeters, -HalfWidthMeters, 0.0), FVector(HalfWidthMeters, HalfWidthMeters, HeightMeters), Color);
		Writer.Add(FVector(-Cap, -Cap, HeightMeters), FVector(Cap, Cap, HeightMeters + Cap), Color);
	}
}
