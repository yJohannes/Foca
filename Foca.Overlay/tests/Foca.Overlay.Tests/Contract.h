#pragma once

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

#include <nlohmann/json.hpp>


/// Reads Foca.Contract, the sample JSON that the GUI's tests read too.
namespace Foca::Tests::Contract
{
    inline std::filesystem::path Repo()
    {
        return std::filesystem::path(__FILE__).parent_path() / ".." / ".." / "..";
    }

    inline nlohmann::json Read(const std::string& name)
    {
        std::ifstream file(Repo() / "Foca.Contract" / name);

        if (!file)
            throw std::runtime_error("Couldn't open Foca.Contract/" + name);

        return nlohmann::json::parse(file);
    }
}
