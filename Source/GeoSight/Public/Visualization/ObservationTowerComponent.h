// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "ObservationTowerComponent.generated.h"

/**
 * An observation tower (FTowerMeshBuilder) standing at the component's
 * location. Purely visual: no collision, so it never blocks the sight lines
 * or height traces of the post it stands for. Drawn larger than life.
 */
UCLASS(NotBlueprintable, ClassGroup = (GeoSight))
class GEOSIGHT_API UObservationTowerComponent : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	UObservationTowerComponent(const FObjectInitializer& ObjectInitializer);

	void SetAccentColor(const FColor& InColor);

protected:
	virtual void OnRegister() override;

private:
	void Rebuild();

	/** Colour of the cabin, platform and roof; tells the scenarios apart. */
	UPROPERTY(EditAnywhere, Category = "GeoSight")
	FColor AccentColor;

	/** 1 = real size (14.5 m); larger so that it can be found from a kilometre away. */
	UPROPERTY(EditAnywhere, Category = "GeoSight", meta = (ClampMin = "0.1", UIMax = "10.0"))
	double VisualScale = 6.0;
};
