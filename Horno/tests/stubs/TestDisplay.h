#pragma once
#include <cassert>
#include <Wire.h>  // Doble nativo compartido por pruebas y render de README

template <typename DisplayType>
void beginTestDisplay(DisplayType& display)
{
    const auto start = fakeMillis;
    display.begin();
    fakeMillis += 50;
    for (unsigned step = 1; step <= 71; ++step)
    {
        assert(display.serviceRecovery() ==
               (step == 71 ? DisplayType::Recovery::Completed : DisplayType::Recovery::InProgress));
        fakeMillis += 5;
    }
    fakeMillis = start;
}
