#include "pch.h"

#include "App.h"


int WINAPI wWinMain(HINSTANCE hinstance, HINSTANCE, LPWSTR, int)
{
    Foca::App app{hinstance};
    return app.Run();
}
