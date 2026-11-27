#include "ARMaterialLibrary.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"

FSoftObjectPath FARMaterialLibrary::ProjectMaterial(const TCHAR* InstanceName)
{
	return FSoftObjectPath(FString::Printf(TEXT("/Game/AR/Materials/%s.%s"), InstanceName, InstanceName));
}

UMaterialInstanceDynamic* FARMaterialLibrary::MakeSurface(UObject* Outer, const TSoftObjectPtr<UMaterialInterface>& Preferred,
	const FLinearColor& Tint, UMaterialInterface* Fallback, const FLinearColor& FallbackColor)
{
	UMaterialInterface* Material = nullptr;
	if (!Preferred.IsNull())
	{
		// Avoid load warnings for content that has not been imported yet.
		const FString Package = Preferred.ToSoftObjectPath().GetLongPackageName();
		if (Preferred.IsValid() || FPackageName::DoesPackageExist(Package))
		{
			Material = Preferred.LoadSynchronous();
		}
	}

	if (Material)
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Material, Outer);
		MID->SetVectorParameterValue(TEXT("Tint"), Tint);
		return MID;
	}
	if (Fallback)
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Fallback, Outer);
		MID->SetVectorParameterValue(TEXT("Color"), FallbackColor);
		return MID;
	}
	return nullptr;
}
