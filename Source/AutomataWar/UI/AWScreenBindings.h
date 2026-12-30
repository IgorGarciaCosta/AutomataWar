#pragma once

#include "Components/Button.h"

#define AW_BIND_SCREEN_BUTTON(Name, Class, Handler) \
    if (UButton* Button = Cast<UButton>(GetWidgetFromName(TEXT(Name)))) \
    { \
        Button->OnClicked.AddUniqueDynamic(this, &Class::Handler); \
    }
