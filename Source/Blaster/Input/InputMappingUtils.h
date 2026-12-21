#pragma once

#include "InputMappingContext.h"

namespace BlasterInput
{
	inline void ReplaceMappings(UInputMappingContext& Context, TArray<FEnhancedActionKeyMapping> Mappings)
	{
		Context.UnmapAll();
		for (const FEnhancedActionKeyMapping& Mapping : Mappings)
		{
			// Preserve triggers, modifiers and player-mappable settings, not just the key.
			Context.MapKey(Mapping.Action, Mapping.Key) = Mapping;
		}
	}
}
