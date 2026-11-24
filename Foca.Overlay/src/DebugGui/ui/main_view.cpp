#include "pch.h"

#include "main_view.h"

#include <string>

#include <imgui/imgui.h>
#include <imgui/misc/cpp/imgui_stdlib.h>

#include "Services.h"
#include "Utils.h"

namespace Foca::Debug
{
    void MainView::Render()
    {
        if (ImGui::Begin("Layers"))
        {
            const auto layerIds =
                Services::WindowManager().GetLayerIdsInZOrder();

            if (ImGui::BeginTable(
                "LayerTable",
                3,
                ImGuiTableFlags_Borders |
                ImGuiTableFlags_RowBg |
                ImGuiTableFlags_Resizable |
                ImGuiTableFlags_ScrollY))
            {
                ImGui::TableSetupColumn("HWND");
                ImGui::TableSetupColumn("Title");
                ImGui::TableSetupColumn("Class");
                ImGui::TableHeadersRow();

                for (const Foca::Windowing::LayerId id : layerIds)
                {
                    ImGui::TableNextRow();

                    ImGui::TableSetColumnIndex(0);
                    ImGui::Text("Layer %d", static_cast<int>(id));

                    for (const HWND hwnd :
                        Services::WindowManager().GetLayerWindowsInZOrder(id))
                    {
                        const auto wi =
                            Foca::Windowing::WindowMonitor::QueryWindowInfo(hwnd);

                        ImGui::TableNextRow();

                        ImGui::TableSetColumnIndex(0);
                        ImGui::Text(
                            "0x%08llX",
                            static_cast<unsigned long long>(
                                reinterpret_cast<std::uintptr_t>(wi.hwnd)));

                        ImGui::TableSetColumnIndex(1);
                        ImGui::TextUnformatted(Utils::WideToUtf8(wi.title).c_str());

                        ImGui::TableSetColumnIndex(2);
                        ImGui::TextUnformatted(Utils::WideToUtf8(wi.class_name).c_str());
                    }
                }

                ImGui::EndTable();
            }
        }

        ImGui::End();


        if (ImGui::Begin("Focus History"))
        {
            const auto history =
                Services::WindowManager().GetWindowMonitor().GetFocusHistory();

            if (ImGui::BeginTable(
                "FocusHistoryTable",
                3,
                ImGuiTableFlags_Borders |
                ImGuiTableFlags_RowBg |
                ImGuiTableFlags_Resizable |
                ImGuiTableFlags_ScrollY))
            {
                ImGui::TableSetupColumn("HWND");
                ImGui::TableSetupColumn("Title");
                ImGui::TableSetupColumn("Class");
                ImGui::TableHeadersRow();

                for (const HWND hwnd : history)
                {
                    const auto wi =
                        Foca::Windowing::WindowMonitor::QueryWindowInfo(hwnd);

                    ImGui::TableNextRow();

                    ImGui::TableSetColumnIndex(0);
                    ImGui::Text(
                        "0x%08llX",
                        static_cast<unsigned long long>(
                            reinterpret_cast<std::uintptr_t>(wi.hwnd)));

                    ImGui::TableSetColumnIndex(1);
                    ImGui::TextUnformatted(Utils::WideToUtf8(wi.title).c_str());

                    ImGui::TableSetColumnIndex(2);
                    ImGui::TextUnformatted(Utils::WideToUtf8(wi.class_name).c_str());
                }

                ImGui::EndTable();
            }
        }

        ImGui::End();

    }
}
