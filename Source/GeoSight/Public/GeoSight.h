// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

DECLARE_LOG_CATEGORY_EXTERN(LogGeoSight, Log, All);

/** Unreal world units are centimetres; GeoSightCore works in metres. One definition, safe in unity builds. */
inline constexpr double CentimetersPerMeter = 100.0;
