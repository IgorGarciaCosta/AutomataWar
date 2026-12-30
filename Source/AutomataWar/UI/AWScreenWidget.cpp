#include "AWScreenWidget.h"
#include "AWUITypes.h"
#include "AWUITheme.h"

void UAWScreenWidget::NativeConstruct()
{
    Super::NativeConstruct();
    if (!UsesAuthoredStyle())
        AWUITheme::Apply(WidgetTree, AWUIColors::AccentCyan);
}
