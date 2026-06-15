#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <imgui_internal.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {

constexpr ImVec2 kDetachedSize(520.0f, 360.0f);

bool g_show_detached = true;
bool g_apply_sync = false;
bool g_log_mismatches = false;
bool g_request_window_pos = true;
ImVec2 g_next_window_pos(120.0f, 120.0f);
double g_last_log_time = 0.0;

void glfw_error_callback(int error, const char* description) {
    std::fprintf(stderr, "GLFW error %d: %s\n", error, description);
}

ImGuiPlatformMonitor monitor_for_buttons() {
    ImGuiPlatformIO& platform_io = ImGui::GetPlatformIO();
    if (!platform_io.Monitors.empty())
        return platform_io.Monitors[0];

    ImGuiViewport* main_viewport = ImGui::GetMainViewport();
    ImGuiPlatformMonitor fallback;
    fallback.MainPos = main_viewport->Pos;
    fallback.MainSize = main_viewport->Size;
    fallback.WorkPos = main_viewport->WorkPos;
    fallback.WorkSize = main_viewport->WorkSize;
    fallback.DpiScale = 1.0f;
    return fallback;
}

void request_window_pos(ImVec2 pos) {
    g_show_detached = true;
    g_request_window_pos = true;
    g_next_window_pos = pos;
}

bool get_platform_pos(ImGuiViewport* viewport, ImVec2* out_pos) {
    if (!viewport || viewport == ImGui::GetMainViewport())
        return false;
    if (!viewport->PlatformWindowCreated || !viewport->PlatformHandle)
        return false;

    int x = 0;
    int y = 0;
    glfwGetWindowPos((GLFWwindow*)viewport->PlatformHandle, &x, &y);
    *out_pos = ImVec2((float)x, (float)y);
    return true;
}

void sync_imgui_viewport_position(ImGuiViewportP* viewport, ImVec2 platform_pos) {
    const ImVec2 old_pos = viewport->Pos;
    if (viewport->Window) {
        ImGui::SetWindowPos(viewport->Window, platform_pos, 0);
        viewport->Window->ViewportPos = platform_pos;
    } else if (viewport->Flags & ImGuiViewportFlags_CanHostOtherWindows) {
        ImGui::TranslateWindowsInViewport(viewport, old_pos, platform_pos,
                                          viewport->LastSize, viewport->Size);
    }

    viewport->Pos = platform_pos;
    viewport->LastPos = platform_pos;
    viewport->LastPlatformPos = platform_pos;
    viewport->UpdateWorkRect();
    viewport->PlatformRequestMove = false;
}

void sync_platform_viewport_positions() {
    ImGuiPlatformIO& platform_io = ImGui::GetPlatformIO();
    ImGuiViewport* main_viewport = ImGui::GetMainViewport();
    for (ImGuiViewport* viewport : platform_io.Viewports) {
        if (!viewport || viewport == main_viewport)
            continue;

        ImVec2 platform_pos;
        if (!get_platform_pos(viewport, &platform_pos))
            continue;

        const float dx = std::fabs(viewport->Pos.x - platform_pos.x);
        const float dy = std::fabs(viewport->Pos.y - platform_pos.y);
        if (dx < 1.0f && dy < 1.0f)
            continue;

        sync_imgui_viewport_position((ImGuiViewportP*)viewport, platform_pos);
    }
}

void maybe_log_mismatches() {
    if (!g_log_mismatches)
        return;

    const double now = glfwGetTime();
    if (now - g_last_log_time < 0.25)
        return;
    g_last_log_time = now;

    ImGuiPlatformIO& platform_io = ImGui::GetPlatformIO();
    ImGuiViewport* main_viewport = ImGui::GetMainViewport();
    for (ImGuiViewport* viewport : platform_io.Viewports) {
        if (!viewport || viewport == main_viewport)
            continue;

        ImVec2 platform_pos;
        if (!get_platform_pos(viewport, &platform_pos))
            continue;

        const float dx = std::fabs(viewport->Pos.x - platform_pos.x);
        const float dy = std::fabs(viewport->Pos.y - platform_pos.y);
        if (dx >= 1.0f || dy >= 1.0f) {
            std::fprintf(stderr,
                         "viewport=%08X cached=(%.0f,%.0f) platform=(%.0f,%.0f) delta=(%.0f,%.0f)\n",
                         viewport->ID,
                         viewport->Pos.x, viewport->Pos.y,
                         platform_pos.x, platform_pos.y,
                         dx, dy);
        }
    }
}

void draw_viewport_table() {
    ImGuiPlatformIO& platform_io = ImGui::GetPlatformIO();
    if (!ImGui::BeginTable("viewports", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
        return;

    ImGui::TableSetupColumn("ID");
    ImGui::TableSetupColumn("Cached viewport pos");
    ImGui::TableSetupColumn("GLFW platform pos");
    ImGui::TableSetupColumn("Delta");
    ImGui::TableSetupColumn("Status");
    ImGui::TableHeadersRow();

    for (ImGuiViewport* viewport : platform_io.Viewports) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::Text("%08X", viewport->ID);

        ImGui::TableSetColumnIndex(1);
        ImGui::Text("(%.0f, %.0f)", viewport->Pos.x, viewport->Pos.y);

        ImGui::TableSetColumnIndex(2);
        ImVec2 platform_pos;
        if (get_platform_pos(viewport, &platform_pos))
            ImGui::Text("(%.0f, %.0f)", platform_pos.x, platform_pos.y);
        else
            ImGui::TextUnformatted("-");

        ImGui::TableSetColumnIndex(3);
        if (get_platform_pos(viewport, &platform_pos)) {
            const float dx = std::fabs(viewport->Pos.x - platform_pos.x);
            const float dy = std::fabs(viewport->Pos.y - platform_pos.y);
            ImGui::Text("(%.0f, %.0f)", dx, dy);

            ImGui::TableSetColumnIndex(4);
            if (dx >= 1.0f || dy >= 1.0f)
                ImGui::TextColored(ImVec4(1.0f, 0.25f, 0.20f, 1.0f), "MISMATCH");
            else
                ImGui::TextColored(ImVec4(0.25f, 0.90f, 0.35f, 1.0f), "OK");
        } else {
            ImGui::TextUnformatted("-");
            ImGui::TableSetColumnIndex(4);
            ImGui::TextUnformatted("main/no handle");
        }
    }

    ImGui::EndTable();
}

void draw_control_window() {
    ImGui::Begin("Viewport edge repro controls");
    ImGui::Checkbox("Apply platform position sync workaround", &g_apply_sync);
    ImGui::Checkbox("Log mismatches to stderr", &g_log_mismatches);
    ImGui::Checkbox("Show detached viewport", &g_show_detached);

    const ImGuiPlatformMonitor monitor = monitor_for_buttons();
    const ImVec2 work_pos = monitor.WorkPos;
    const ImVec2 work_size = monitor.WorkSize;
    const ImVec2 interior_pos(work_pos.x + 120.0f, work_pos.y + 120.0f);

    if (ImGui::Button("Spawn / reset detached viewport"))
        request_window_pos(interior_pos);
    ImGui::SameLine();
    if (ImGui::Button("Request left-edge clamp"))
        request_window_pos(ImVec2(work_pos.x - 120.0f, work_pos.y + 160.0f));
    ImGui::SameLine();
    if (ImGui::Button("Request bottom-edge clamp")) {
        request_window_pos(ImVec2(work_pos.x + 160.0f,
                                  work_pos.y + work_size.y - kDetachedSize.y + 180.0f));
    }

    ImGui::Text("Monitor work area: pos=(%.0f, %.0f) size=(%.0f, %.0f)",
                work_pos.x, work_pos.y, work_size.x, work_size.y);
    ImGui::TextUnformatted("Old behavior: leave workaround unchecked and request an edge clamp.");
    ImGui::TextUnformatted("New behavior: enable workaround and repeat; cached/platform positions should converge.");

    draw_viewport_table();
    ImGui::End();
}

void draw_detached_window() {
    if (!g_show_detached)
        return;

    ImGuiWindowClass window_class;
    window_class.ViewportFlagsOverrideSet = ImGuiViewportFlags_NoAutoMerge;
    ImGui::SetNextWindowClass(&window_class);

    if (g_request_window_pos) {
        ImGui::SetNextWindowPos(g_next_window_pos, ImGuiCond_Always);
        ImGui::SetNextWindowSize(kDetachedSize, ImGuiCond_Always);
        g_request_window_pos = false;
    } else {
        ImGui::SetNextWindowSize(kDetachedSize, ImGuiCond_FirstUseEver);
    }

    ImGui::Begin("Detached viewport repro", &g_show_detached);
    ImGui::TextUnformatted("Drag this OS window into a monitor edge.");
    ImGui::TextUnformatted("When stale, hover/clicks land offset from the cursor.");

    ImGuiViewport* viewport = ImGui::GetWindowViewport();
    ImVec2 platform_pos;
    const bool has_platform_pos = get_platform_pos(viewport, &platform_pos);
    const float dx = has_platform_pos ? std::fabs(viewport->Pos.x - platform_pos.x) : 0.0f;
    const float dy = has_platform_pos ? std::fabs(viewport->Pos.y - platform_pos.y) : 0.0f;

    ImGui::Separator();
    ImGui::Text("Viewport ID: %08X", viewport->ID);
    ImGui::Text("Cached viewport pos: (%.0f, %.0f)", viewport->Pos.x, viewport->Pos.y);
    if (has_platform_pos)
        ImGui::Text("GLFW platform pos: (%.0f, %.0f)", platform_pos.x, platform_pos.y);
    else
        ImGui::TextUnformatted("GLFW platform pos: not created yet");
    ImGui::Text("Delta: (%.0f, %.0f)", dx, dy);
    ImGui::Text("Workaround: %s", g_apply_sync ? "on" : "off");

    ImGui::Separator();
    ImGui::TextUnformatted("Hit-test markers:");
    ImGui::Button("Top-left marker", ImVec2(160.0f, 40.0f));
    ImGui::SameLine();
    ImGui::Button("Top-right marker", ImVec2(160.0f, 40.0f));
    ImGui::Button("Lower marker", ImVec2(330.0f, 40.0f));
    ImGui::End();
}

} // namespace

int main(int, char**) {
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit())
        return 1;

    const char* glsl_version = "#version 130";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);

    GLFWwindow* window = glfwCreateWindow(1280, 720, "ImGui viewport edge repro", nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
    // Keep the control UI hosted in the main viewport. The detached repro
    // window sets ImGuiViewportFlags_NoAutoMerge through ImGuiWindowClass.
    io.ConfigViewportsNoAutoMerge = false;

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
        style.WindowRounding = 0.0f;
        style.Colors[ImGuiCol_WindowBg].w = 1.0f;
    }

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glsl_version);

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        draw_control_window();
        draw_detached_window();
        maybe_log_mismatches();

        ImGui::Render();
        int display_w = 0;
        int display_h = 0;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(0.10f, 0.12f, 0.14f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
            GLFWwindow* backup_context = glfwGetCurrentContext();
            ImGui::UpdatePlatformWindows();
            if (g_apply_sync)
                sync_platform_viewport_positions();
            ImGui::RenderPlatformWindowsDefault();
            glfwMakeContextCurrent(backup_context);
        }

        glfwSwapBuffers(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
