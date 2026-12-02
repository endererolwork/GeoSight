// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

namespace GeoSight::Placement
{
	class FCoverageMatrix;

	/**
	 * Weighted probabilistic coverage of a set of observer sites S:
	 *
	 *     F(S) = sum_c  w_c * (1 - prod_{s in S} (1 - P[s][c]))
	 *
	 * i.e. the expected weight of the cells seen by at least one observer
	 * (sightings treated as independent). F is monotone and submodular, so
	 * the greedy algorithm is within (1 - 1/e) of the optimum.
	 *
	 * The matrix must outlive the objective.
	 */
	class GEOSIGHTCORE_API FCoverageObjective
	{
	public:
		/** Empty weights mean every cell weighs 1. */
		explicit FCoverageObjective(const FCoverageMatrix& InMatrix, TArray<double> InCellWeights = {});

		int32 NumSites() const;
		int32 NumCells() const;
		double GetTotalWeight() const { return TotalWeight; }

		double Evaluate(TConstArrayView<int32> Sites) const;

		/** Evaluate(Sites) / total weight, in [0, 1]. */
		double EvaluateFraction(TConstArrayView<int32> Sites) const;

		/** Per cell: probability that at least one of the sites sees it. */
		TArray<double> CombinedProbability(TConstArrayView<int32> Sites) const;

		/**
		 * Gain of adding Site, given each cell's current probability of being
		 * missed by every chosen site (1 for an empty set).
		 */
		double MarginalGain(int32 Site, TConstArrayView<double> MissProbability) const;

		/** MissProbability[c] *= 1 - P[Site][c]. */
		void Include(int32 Site, TArrayView<double> MissProbability) const;

		/** All-ones miss vector for an empty set. */
		TArray<double> MakeEmptyMissProbability() const;

	private:
		double WeightOf(int32 Cell) const { return CellWeights.Num() > 0 ? CellWeights[Cell] : 1.0; }

		const FCoverageMatrix& Matrix;
		TArray<double> CellWeights;
		double TotalWeight = 0.0;
	};
}
