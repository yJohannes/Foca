#pragma once

#include <windows.h>

#include "Material.h"
#include "Settings/Settings.h"



namespace Foca::Backdrop
{
    void Apply(HWND hWnd, const Foca::Settings::Settings& settings);
}
