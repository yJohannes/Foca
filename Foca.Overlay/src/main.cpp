#include "pch.h"

#include "App/App.h"


int WINAPI wWinMain(HINSTANCE hinstance, HINSTANCE, LPWSTR, int)
{
    Foca::App app{hinstance};
    return app.Run();
}
