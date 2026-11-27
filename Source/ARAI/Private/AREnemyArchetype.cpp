#include "AREnemyArchetype.h"

FPrimaryAssetId UAREnemyArchetype::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("AREnemyArchetype"), GetFName());
}
