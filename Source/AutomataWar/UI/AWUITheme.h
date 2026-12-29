#pragma once

#include "CoreMinimal.h"

class UWidgetTree;

/** The AW-80 visual theme is shared by every screen, including nested player docks. */
namespace AWUITheme
{
    void Apply(UWidgetTree *Tree, const FLinearColor &Accent);
}
