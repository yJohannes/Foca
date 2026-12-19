#pragma once

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

#include <nlohmann/json.hpp>


/// Finds Foca.Contract, which is in the main Foca repository and not in this one.
/// It has the sample JSON that the GUI's tests read too.
namespace Foca::Tests::Contract
{
    inline std::filesystem::path MainRepo()
    {
        return std::filesystem::path(__FILE__).parent_path() / ".." / ".." / "..";
    }

    inline bool IsAvailable()
    {
        return std::filesystem::exists(MainRepo() / "Foca.slnx");
    }

    inline nlohmann::json Read(const std::string& name)
    {
        std::ifstream file(MainRepo() / "Foca.Contract" / name);

        if (!file)
            throw std::runtime_error("Couldn't open Foca.Contract/" + name);

        return nlohmann::json::parse(file);
    }
}

/// Put this first in every test that reads the contract.
#define SKIP_WITHOUT_CONTRACT() \
    if (!Foca::Tests::Contract::IsAvailable()) \
        GTEST_SKIP() << "Needs Foca.Contract from the main Foca repository."
