#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPtr.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;

/**
 * Chooses between authored/imported surface materials and the engine graybox material.
 * Imported AR master materials expose a "Tint" vector parameter (variation per instance);
 * the graybox fallback (/Engine/BasicShapes/BasicShapeMaterial) exposes "Color".
 */
struct ARCORE_API FARMaterialLibrary
{
	/** Default project material paths created by Tools/Unreal/ar_import_assets.py. */
	static FSoftObjectPath ProjectMaterial(const TCHAR* InstanceName);

	/**
	 * Returns a MID of Preferred tinted by Tint when Preferred exists, otherwise a MID of
	 * Fallback colored with FallbackColor. Null if neither exists.
	 */
	static UMaterialInstanceDynamic* MakeSurface(UObject* Outer, const TSoftObjectPtr<UMaterialInterface>& Preferred,
		const FLinearColor& Tint, UMaterialInterface* Fallback, const FLinearColor& FallbackColor);
};
