// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * Pure maths of the minimap: projects dungeon grid cells to the map like the game camera sees them.
 * The map is turned by the camera yaw (so "up" on the map is "up" on screen) and squashed vertically
 * by the camera pitch (so rooms look like the tilted floor of the diorama).
 * Map space has Y pointing down, like Slate, and one grid cell = one unit.
 */
struct ZOMBIEESCAPE_API FMinimapProjection
{
	/** Linear map x' = A*x + B*y, y' = C*x + D*y applied to the unrotated map (grid +X up, +Y right). */
	float A = 1.f;
	float B = 0.f;
	float C = 0.f;
	float D = 1.f;

	/**
	 * @param CameraYawDegrees  Camera yaw; 0 keeps grid +X pointing up.
	 * @param VerticalScale     Squash of the vertical axis after turning (1 = top-down, sin(|pitch|) = camera tilt).
	 */
	static FMinimapProjection Make(float CameraYawDegrees, float VerticalScale);

	/** Applies the map to an offset of the unrotated map (Y down). */
	FVector2f Transform(const FVector2f& Offset) const { return FVector2f(A * Offset.X + B * Offset.Y, C * Offset.X + D * Offset.Y); }

	/** Map offset of a grid cell relative to the grid origin, in cells. */
	FVector2f ProjectCell(const FIntPoint& Cell) const { return Transform(FVector2f(float(Cell.Y), float(-Cell.X))); }

	/** Half size (x, y) of the screen box that holds a projected square of the given side. */
	FVector2f ProjectedHalfExtent(float Side) const;
};
