// Copyright (c) 2026 Ender Erol. MIT License.

#include "Detection/IDetectionModel.h"
#include "Detection/LogisticDetectionModel.h"
#include "Misc/AutomationTest.h"
#include "Patrol/DetectionMeter.h"
#include "Patrol/PatrolSimulation.h"
#include "Patrol/PointExposure.h"
#include "Patrol/PolylinePath.h"
#include "Terrain/GaussianHillHeightField.h"
#include "Visibility/HeightFieldLineOfSightQuery.h"
#include "Visualization/OverlayPalette.h"
#include "Visualization/PatrolMeshBuilder.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace GeoSight;

namespace
{
	/**
	 * Observer tower at the origin (eyes 10 m up), a 100 m hill at x = 500 m.
	 * Ground at x = 800 m right behind the hill is hidden; x = 300 m, in front of it, is open.
	 */
	struct FPatrolTerrain
	{
		Terrain::FGaussianHillHeightField HillTerrain{0.0};
		Visibility::FHeightFieldLineOfSightQuery LineOfSight{HillTerrain};
		Detection::FPerfectDetectionModel Perfect;
		Patrol::FPointExposureEvaluator Evaluator{LineOfSight, Perfect, Visibility::FSightHeights{10.0, 1.0}};
		TArray<FVector> Observers{FVector::ZeroVector};

		FPatrolTerrain()
		{
			HillTerrain.AddHill(Terrain::FGaussianHill{FVector2D(500.0, 0.0), 100.0, 50.0});
		}

		FVector Ground(double X, double Y) const { return FVector(X, Y, HillTerrain.HeightAt(X, Y)); }
	};

	Patrol::FPatrolSettings TenMetersPerSecond()
	{
		Patrol::FPatrolSettings Settings;
		Settings.SpeedMetersPerSecond = 10.0;
		Settings.Meter.SecondsToDetect = 4.0;
		return Settings;
	}

	void RunToEnd(Patrol::FPatrolSimulation& Simulation, double FrameSeconds)
	{
		for (int32 Frame = 0; Frame < 1000000 && !Simulation.IsFinished(); ++Frame)
		{
			Simulation.Advance(FrameSeconds);
		}
	}
}

BEGIN_DEFINE_SPEC(FPatrolSpec, "GeoSight.Core.Patrol",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FPatrolSpec)

void FPatrolSpec::Define()
{
	Describe("FPolylinePath", [this]()
	{
		It("measures the path and interpolates along it, clamped to its ends", [this]()
		{
			const Patrol::FPolylinePath Path({FVector(0, 0, 0), FVector(100, 0, 0), FVector(100, 50, 0)});
			TestNearlyEqual("Length", Path.GetLengthMeters(), 150.0, 1e-9);
			TestTrue("Middle of the first segment", Path.PointAt(40.0).Equals(FVector(40, 0, 0), 1e-9));
			TestTrue("Middle of the second segment", Path.PointAt(125.0).Equals(FVector(100, 25, 0), 1e-9));
			TestTrue("Before the start", Path.PointAt(-5.0).Equals(FVector(0, 0, 0), 1e-9));
			TestTrue("After the end", Path.PointAt(500.0).Equals(FVector(100, 50, 0), 1e-9));
			TestEqual("Segment of 40 m", Path.SegmentAt(40.0), 0);
			TestEqual("Segment of 100 m (a joint belongs to the next segment)", Path.SegmentAt(100.0), 1);
			TestEqual("Segment past the end", Path.SegmentAt(500.0), 1);
			TestTrue("Direction on the second segment", Path.DirectionAt(120.0).Equals(FVector(0, 1, 0), 1e-9));
		});

		It("copes with paths too short to move along", [this]()
		{
			const Patrol::FPolylinePath Empty({});
			const Patrol::FPolylinePath Single({FVector(5, 5, 5)});
			TestEqual("No segment", Empty.SegmentAt(0.0), INDEX_NONE);
			TestTrue("A single point stays put", Single.PointAt(10.0).Equals(FVector(5, 5, 5)));
			TestEqual("Zero length", Single.GetLengthMeters(), 0.0);
		});
	});

	Describe("FPointExposureEvaluator", [this]()
	{
		It("sees open ground and not the ground behind the hill", [this]()
		{
			const FPatrolTerrain World;
			const Patrol::FPointExposure Open = World.Evaluator.Evaluate(World.Ground(300.0, 0.0), World.Observers);
			const Patrol::FPointExposure Hidden = World.Evaluator.Evaluate(World.Ground(800.0, 0.0), World.Observers);
			TestTrue("Open ground is in sight", Open.Observers[0].bInSight);
			TestEqual("Perfect sensor in sight", Open.SeenProbability, 1.0);
			TestFalse("Behind the hill is out of sight", Hidden.Observers[0].bInSight);
			TestEqual("Out of sight cannot be seen", Hidden.SeenProbability, 0.0);
			TestEqual("Counted in sight", Open.NumInSight() + Hidden.NumInSight(), 1);
		});

		It("combines observers as independent chances: 1 - (1 - p1)(1 - p2)", [this]()
		{
			const Terrain::FGaussianHillHeightField Flat(0.0);
			const Visibility::FHeightFieldLineOfSightQuery LineOfSight(Flat);
			const Detection::FLogisticDetectionModel Sensor(1000.0, 200.0);
			const Patrol::FPointExposureEvaluator Evaluator(LineOfSight, Sensor, Visibility::FSightHeights{2.0, 2.0});
			const TArray<FVector> Observers{FVector(-800.0, 0, 0), FVector(1200.0, 0, 0)};

			const Patrol::FPointExposure Exposure = Evaluator.Evaluate(FVector::ZeroVector, Observers);
			const double P1 = Sensor.Probability(800.0);
			const double P2 = Sensor.Probability(1200.0);
			TestNearlyEqual("Near observer", Exposure.Observers[0].DetectionProbability, P1, 1e-12);
			TestNearlyEqual("Far observer", Exposure.Observers[1].DetectionProbability, P2, 1e-12);
			TestNearlyEqual("Combined", Exposure.SeenProbability, 1.0 - (1.0 - P1) * (1.0 - P2), 1e-12);
			TestTrue("Two observers see more than the better one alone", Exposure.SeenProbability > P1);
		});
	});

	Describe("FDetectionMeter", [this]()
	{
		It("detects a target in plain view after SecondsToDetect, a faint one later", [this]()
		{
			Patrol::FDetectionMeter Sharp(Patrol::FDetectionMeter::FSettings{4.0, 0.15});
			Patrol::FDetectionMeter Faint(Patrol::FDetectionMeter::FSettings{4.0, 0.15});
			double SharpSeconds = 0.0;
			double FaintSeconds = 0.0;
			for (int32 Step = 1; Step <= 400; ++Step)
			{
				if (Sharp.Update(1.0, 0.05)) { SharpSeconds = Step * 0.05; }
				if (Faint.Update(0.5, 0.05)) { FaintSeconds = Step * 0.05; }
			}
			TestNearlyEqual("Full view: 4 s", SharpSeconds, 4.0, 0.051);
			TestNearlyEqual("Half the chance: twice as long", FaintSeconds, 8.0, 0.051);
		});

		It("forgets a short glimpse and stays detected once detected", [this]()
		{
			Patrol::FDetectionMeter Meter(Patrol::FDetectionMeter::FSettings{4.0, 0.25});
			Meter.Update(1.0, 2.0);
			TestNearlyEqual("Half full after 2 s", Meter.GetLevel(), 0.5, 1e-12);
			Meter.Update(0.0, 1.0);
			TestNearlyEqual("Drains out of sight", Meter.GetLevel(), 0.25, 1e-12);
			Meter.Update(0.0, 10.0);
			TestEqual("Never below zero", Meter.GetLevel(), 0.0);
			TestTrue("Detects", Meter.Update(1.0, 5.0));
			TestFalse("Reports the detection once", Meter.Update(1.0, 1.0));
			Meter.Update(0.0, 100.0);
			TestTrue("Stays detected", Meter.IsDetected());
			TestEqual("Stays full", Meter.GetLevel(), 1.0);
		});
	});

	Describe("FPatrolSimulation", [this]()
	{
		It("drives behind the hill without being detected", [this]()
		{
			const FPatrolTerrain World;
			Patrol::FPatrolSimulation Drive(Patrol::FPolylinePath({World.Ground(800.0, -30.0), World.Ground(800.0, 30.0)}),
				World.HillTerrain, World.Evaluator, World.Observers, TenMetersPerSecond());
			RunToEnd(Drive, 1.0 / 60.0);
			TestTrue("Reached the end", Drive.IsFinished());
			TestFalse("Not detected", Drive.IsDetected());
			TestEqual("Never in sight", Drive.GetExposedMeters(), 0.0);
			TestEqual("Meter empty", Drive.GetMeterLevel(), 0.0);
		});

		It("keeps the vehicle on the ground between the corners of the path", [this]()
		{
			const FPatrolTerrain World;
			// Both corners on flat ground; the straight line between them runs through the 100 m hill.
			Patrol::FPatrolSimulation Drive(Patrol::FPolylinePath({FVector(300.0, 0.0, 0.0), FVector(700.0, 0.0, 0.0)}),
				World.HillTerrain, World.Evaluator, World.Observers, TenMetersPerSecond());
			Drive.Advance(20.0);  // 200 m: on top of the hill
			const FVector Position = Drive.GetPositionMeters();
			TestNearlyEqual("On the ground", Position.Z, World.HillTerrain.HeightAt(Position.X, Position.Y), 1e-9);
			TestTrue("Near the hilltop, not on the straight line at 0 m", Position.Z > 99.0);
			TestTrue("Seen up there", Drive.GetExposure().Observers[0].bInSight);
		});

		It("is detected in the open after SecondsToDetect of driving", [this]()
		{
			const FPatrolTerrain World;
			Patrol::FPatrolSimulation Drive(Patrol::FPolylinePath({World.Ground(300.0, -400.0), World.Ground(300.0, 400.0)}),
				World.HillTerrain, World.Evaluator, World.Observers, TenMetersPerSecond());
			RunToEnd(Drive, 1.0 / 60.0);
			TestTrue("Detected", Drive.IsDetected());
			const TOptional<Patrol::FDetectionEvent>& Detection = Drive.GetDetection();
			TestTrue("Has a detection event", Detection.IsSet());
			if (Detection)
			{
				TestNearlyEqual("After 4 s", Detection->ElapsedSeconds, 4.0, 0.051);
				TestNearlyEqual("40 m along at 10 m/s", Detection->DistanceMeters, 40.0, 0.51);
				TestTrue("Where it was", Detection->PositionMeters.Equals(World.Ground(300.0, -400.0 + Detection->DistanceMeters), 1e-6));
			}
			TestNearlyEqual("Whole route in sight", Drive.GetExposedMeters(), 800.0, 1e-6);
		});

		It("gives the same result at any frame rate", [this]()
		{
			const FPatrolTerrain World;
			const Patrol::FPolylinePath Path({World.Ground(800.0, 0.0), World.Ground(800.0, 400.0), World.Ground(300.0, 400.0)});
			Patrol::FPatrolSimulation Slow(Path, World.HillTerrain, World.Evaluator, World.Observers, TenMetersPerSecond());
			Patrol::FPatrolSimulation Fast(Path, World.HillTerrain, World.Evaluator, World.Observers, TenMetersPerSecond());
			RunToEnd(Slow, 1.0 / 30.0);
			RunToEnd(Fast, 1.0 / 144.0);
			TestTrue("Both detected", Slow.IsDetected() && Fast.IsDetected());
			if (Slow.GetDetection() && Fast.GetDetection())
			{
				TestEqual("Same detection distance", Slow.GetDetection()->DistanceMeters, Fast.GetDetection()->DistanceMeters);
			}
			TestEqual("Same metres in sight", Slow.GetExposedMeters(), Fast.GetExposedMeters());
		});

		It("splits the trail into unseen and seen runs that join without gaps", [this]()
		{
			const FPatrolTerrain World;
			TArray<FVector> Points;
			for (double Y = 0.0; Y <= 400.0; Y += 100.0)
			{
				Points.Add(World.Ground(800.0, Y));  // starts hidden behind the hill, comes into view
			}
			Patrol::FPatrolSimulation Drive(Patrol::FPolylinePath(Points), World.HillTerrain, World.Evaluator, World.Observers, TenMetersPerSecond());
			Drive.Advance(35.0);  // 350 m: inside the last segment

			const TArray<Patrol::FTrailRun> Runs = Drive.GetTrailRuns();
			TestTrue("At least two runs", Runs.Num() >= 2);
			if (Runs.Num() >= 2)
			{
				TestFalse("Starts unseen", Runs[0].bSeen);
				TestTrue("Ends seen", Runs.Last().bSeen);
				bool bJoined = true;
				bool bAlternates = true;
				for (int32 Index = 1; Index < Runs.Num(); ++Index)
				{
					bJoined &= Runs[Index].PointsMeters[0].Equals(Runs[Index - 1].PointsMeters.Last());
					bAlternates &= Runs[Index].bSeen != Runs[Index - 1].bSeen;
				}
				TestTrue("Each run starts where the last one ended", bJoined);
				TestTrue("Runs alternate", bAlternates);
				TestTrue("Trail ends at the vehicle", Runs.Last().PointsMeters.Last().Equals(Drive.GetPositionMeters(), 1e-9));
			}
		});
	});

	Describe("FPatrolMeshBuilder", [this]()
	{
		It("builds a closed vehicle that faces its direction", [this]()
		{
			for (const FVector& Direction : {FVector(0, 1, 0), FVector(-1, 0, 0), FVector(1, 1, 0)})
			{
				Visualization::FHeatmapMesh Mesh;
				const FVector Ground(100.0, 200.0, 50.0);
				Visualization::FPatrolMeshBuilder::AppendVehicle(Mesh, Ground, Direction, Visualization::Palette::PatrolVehicle, 2.0);
				TestEqual("Four boxes of 24 vertices", Mesh.VerticesMeters.Num(), 96);
				TestEqual("12 triangles per box", Mesh.Triangles.Num(), 4 * 12 * 3);

				// The cab (last box) sits ahead of the centre.
				FVector CabCenter = FVector::ZeroVector;
				for (int32 Vertex = 72; Vertex < 96; ++Vertex)
				{
					CabCenter += Mesh.VerticesMeters[Vertex] / 24.0;
				}
				TestTrue("Cab is in front", FVector::DotProduct(CabCenter - Ground, Direction.GetSafeNormal()) > 1.0);

				double Top = -1e9;
				for (const FVector& Vertex : Mesh.VerticesMeters)
				{
					Top = FMath::Max(Top, Vertex.Z);
				}
				TestNearlyEqual("Scaled height", Top - Ground.Z, Visualization::FPatrolMeshBuilder::VehicleHeightMeters * 2.0, 1e-9);
			}
		});

		It("builds a sight-line beam between two points at any slope", [this]()
		{
			const FVector From(0.0, 0.0, 110.0);
			const FVector To(600.0, -300.0, 40.0);
			Visualization::FHeatmapMesh Mesh;
			Visualization::FPatrolMeshBuilder::AppendBeam(Mesh, From, To, Visualization::Palette::TrailSeen, 2.0);
			TestEqual("One box", Mesh.VerticesMeters.Num(), 24);

			const FVector Axis = (To - From).GetSafeNormal();
			const FVector Middle = (From + To) * 0.5;
			double MinAlong = 1e9;
			double MaxAlong = -1e9;
			double MaxAcross = 0.0;
			bool bOutward = true;
			for (int32 Vertex = 0; Vertex < Mesh.VerticesMeters.Num(); ++Vertex)
			{
				const FVector Offset = Mesh.VerticesMeters[Vertex] - From;
				const double Along = FVector::DotProduct(Offset, Axis);
				MinAlong = FMath::Min(MinAlong, Along);
				MaxAlong = FMath::Max(MaxAlong, Along);
				MaxAcross = FMath::Max(MaxAcross, (Offset - Axis * Along).Size());
			}
			for (int32 Quad = 0; Quad < 6; ++Quad)
			{
				FVector Center = FVector::ZeroVector;
				for (int32 Corner = 0; Corner < 4; ++Corner)
				{
					Center += Mesh.VerticesMeters[Quad * 4 + Corner] / 4.0;
				}
				bOutward &= FVector::DotProduct(Mesh.Normals[Quad * 4], Center - Middle) > 0.0;
			}
			TestNearlyEqual("Starts at From", MinAlong, 0.0, 1e-9);
			TestNearlyEqual("Ends at To", MaxAlong, FVector::Distance(From, To), 1e-9);
			TestNearlyEqual("Corner of a 4 m square section", MaxAcross, 2.0 * UE_DOUBLE_SQRT_2, 1e-9);
			TestTrue("Normals point outwards", bOutward);
		});

		It("puts every normal on the outside of the beacon", [this]()
		{
			Visualization::FHeatmapMesh Mesh;
			const FVector Ground(0.0, 0.0, 10.0);
			Visualization::FPatrolMeshBuilder::AppendBeacon(Mesh, Ground, Visualization::Palette::TrailSeen, 60.0, 2.0);
			bool bOutward = true;
			for (int32 Quad = 0; Quad < 6; ++Quad)  // the column
			{
				FVector Center = FVector::ZeroVector;
				for (int32 Corner = 0; Corner < 4; ++Corner)
				{
					Center += Mesh.VerticesMeters[Quad * 4 + Corner] / 4.0;
				}
				bOutward &= FVector::DotProduct(Mesh.Normals[Quad * 4], Center - (Ground + FVector(0, 0, 30.0))) > 0.0;
			}
			TestTrue("Normals point outwards", bOutward);
			TestEqual("Colour", Mesh.Colors[0], Visualization::Palette::TrailSeen);
		});
	});
}

#endif
