#include "TableObstacleHealthWidget.h"

#include "Components/ProgressBar.h"
#include "AWUITypes.h"

void UTableObstacleHealthWidget::SetHealthPercent(float InPercent)
{
    if (HealthBar)
    {
        HealthBar->SetFillColorAndOpacity(AWUIColors::AccentCyan);
        HealthBar->SetPercent(FMath::Clamp(InPercent, 0.f, 1.f));
    }
}
