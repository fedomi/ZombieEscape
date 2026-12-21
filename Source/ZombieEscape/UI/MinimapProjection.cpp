// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/MinimapProjection.h"

FMinimapProjection FMinimapProjection::Make(float CameraYawDegrees, float VerticalScale)
{
	// Screen up must be the camera's forward direction: the grid turns by -yaw (Slate angles are clockwise).
	float Sin = 0.f;
	float Cos = 1.f;
	FMath::SinCos(&Sin, &Cos, FMath::DegreesToRadians(-CameraYawDegrees));

	FMinimapProjection Result;
	Result.A = Cos;
	Result.B = -Sin;
	Result.C = Sin * VerticalScale;
	Result.D = Cos * VerticalScale;
	return Result;
}

FVector2f FMinimapProjection::ProjectedHalfExtent(float Side) const
{
	const float Half = Side * 0.5f;
	return FVector2f((FMath::Abs(A) + FMath::Abs(B)) * Half, (FMath::Abs(C) + FMath::Abs(D)) * Half);
}
