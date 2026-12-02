// Copyright (c) 2026 Ender Erol. MIT License.

#include "Placement/CoverageObjective.h"

#include "Placement/CoverageMatrix.h"

namespace GeoSight::Placement
{
	FCoverageObjective::FCoverageObjective(const FCoverageMatrix& InMatrix, TArray<double> InCellWeights)
		: Matrix(InMatrix)
		, CellWeights(MoveTemp(InCellWeights))
	{
		check(CellWeights.Num() == 0 || CellWeights.Num() == Matrix.NumCells());
		for (int32 Cell = 0; Cell < Matrix.NumCells(); ++Cell)
		{
			check(WeightOf(Cell) >= 0.0);
			TotalWeight += WeightOf(Cell);
		}
	}

	int32 FCoverageObjective::NumSites() const
	{
		return Matrix.NumSites();
	}

	int32 FCoverageObjective::NumCells() const
	{
		return Matrix.NumCells();
	}

	double FCoverageObjective::Evaluate(TConstArrayView<int32> Sites) const
	{
		const TArray<double> Seen = CombinedProbability(Sites);
		double Sum = 0.0;
		for (int32 Cell = 0; Cell < Seen.Num(); ++Cell)
		{
			Sum += WeightOf(Cell) * Seen[Cell];
		}
		return Sum;
	}

	double FCoverageObjective::EvaluateFraction(TConstArrayView<int32> Sites) const
	{
		return TotalWeight > 0.0 ? Evaluate(Sites) / TotalWeight : 0.0;
	}

	TArray<double> FCoverageObjective::CombinedProbability(TConstArrayView<int32> Sites) const
	{
		TArray<double> Miss = MakeEmptyMissProbability();
		for (const int32 Site : Sites)
		{
			Include(Site, Miss);
		}
		for (double& Value : Miss)
		{
			Value = 1.0 - Value;
		}
		return Miss;
	}

	double FCoverageObjective::MarginalGain(int32 Site, TConstArrayView<double> MissProbability) const
	{
		check(MissProbability.Num() == Matrix.NumCells());
		const TConstArrayView<double> Row = Matrix.GetRow(Site);
		double Gain = 0.0;
		for (int32 Cell = 0; Cell < Row.Num(); ++Cell)
		{
			Gain += WeightOf(Cell) * MissProbability[Cell] * Row[Cell];
		}
		return Gain;
	}

	void FCoverageObjective::Include(int32 Site, TArrayView<double> MissProbability) const
	{
		check(MissProbability.Num() == Matrix.NumCells());
		const TConstArrayView<double> Row = Matrix.GetRow(Site);
		for (int32 Cell = 0; Cell < Row.Num(); ++Cell)
		{
			MissProbability[Cell] *= 1.0 - Row[Cell];
		}
	}

	TArray<double> FCoverageObjective::MakeEmptyMissProbability() const
	{
		TArray<double> Miss;
		Miss.Init(1.0, Matrix.NumCells());
		return Miss;
	}
}
