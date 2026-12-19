#include "pch.h"

#include <gtest/gtest.h>

#include "App/Services.h"


// A second overlay exits before Initialize(), which used to crash in Shutdown().
TEST(Services, ShutdownWithoutInitializeIsSafe)
{
    Foca::Services::Shutdown();
    Foca::Services::Shutdown();
}
