// icu4c-showcase: GLFW window + OpenGL 3.3 core + Dear ImGui, one tab per
// ICU API area.
//
// Command line (all optional):
//   --font-dir <dir>     where the Noto fonts are (default: the build tree
//                        directory filled by cmake/Fonts.cmake)
//   --tab <name>         open this tab first (prefix match, case-insensitive)
//   --frames <n>         render n frames, then exit (smoke test in CI)
//   --screenshot <file>  with --frames: save the last frame (PNG when libpng
//                        is linked, PPM otherwise)
//   --hidden             do not show the window (for --frames/--screenshot)
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <glad/gl.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <unicode/uchar.h>      // U_UNICODE_VERSION
#include <unicode/uclean.h>
#include <unicode/uversion.h>

#ifdef ICU_SHOWCASE_HAS_PNG
#include <png.h>
#endif

#include "app/fonts.hpp"
#include "app/tabs.hpp"

#ifndef ICU_SHOWCASE_FONT_DIR
#define ICU_SHOWCASE_FONT_DIR "fonts"
#endif

namespace {

struct Options {
    std::string font_dir = ICU_SHOWCASE_FONT_DIR;
    std::string first_tab;
    std::string screenshot;
    int frames = 0;         // 0 = run until the window is closed
    bool hidden = false;
};

Options parse_options(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        const bool has_value = i + 1 < argc;
        if (arg == "--font-dir" && has_value) {
            options.font_dir = argv[++i];
        } else if (arg == "--tab" && has_value) {
            options.first_tab = argv[++i];
        } else if (arg == "--frames" && has_value) {
            options.frames = std::atoi(argv[++i]);
        } else if (arg == "--screenshot" && has_value) {
            options.screenshot = argv[++i];
        } else if (arg == "--hidden") {
            options.hidden = true;
        } else {
            std::fprintf(stderr, "unknown or incomplete option: %s\n", arg.c_str());
        }
    }
    return options;
}

bool starts_with_ignoring_case(const char* text, const std::string& prefix) {
    for (size_t i = 0; i < prefix.size(); ++i) {
        if (text[i] == '\0' ||
            std::tolower(static_cast<unsigned char>(text[i])) != std::tolower(static_cast<unsigned char>(prefix[i]))) {
            return false;
        }
    }
    return true;
}

// Reads the back buffer and writes it to a file.
bool save_screenshot(const std::string& path, int width, int height) {
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
#ifdef ICU_SHOWCASE_HAS_PNG
    // libpng "simplified API". OpenGL rows are bottom-up; a negative row
    // stride tells libpng the same.
    png_image image;
    std::memset(&image, 0, sizeof(image));
    image.version = PNG_IMAGE_VERSION;
    image.width = static_cast<png_uint_32>(width);
    image.height = static_cast<png_uint_32>(height);
    image.format = PNG_FORMAT_RGBA;
    // The window has no meaningful alpha: force it opaque.
    for (size_t i = 3; i < pixels.size(); i += 4) pixels[i] = 255;
    return png_image_write_to_file(&image, path.c_str(), 0, pixels.data(), -width * 4, nullptr) != 0;
#else
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (file == nullptr) return false;
    std::fprintf(file, "P6\n%d %d\n255\n", width, height);
    for (int y = height - 1; y >= 0; --y) {
        for (int x = 0; x < width; ++x) {
            std::fwrite(&pixels[(static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4], 1, 3, file);
        }
    }
    std::fclose(file);
    return true;
#endif
}

void draw_main_window(const Options& options, bool first_frame) {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::Begin("icu4c-showcase", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);

    ImGui::TextDisabled("ICU4C %s  |  Unicode %s  |  right-click a value to copy it", U_ICU_VERSION, U_UNICODE_VERSION);

    if (ImGui::BeginTabBar("areas", ImGuiTabBarFlags_FittingPolicyScroll | ImGuiTabBarFlags_TabListPopupButton)) {
        for (const app::Tab& tab : app::tabs()) {
            ImGuiTabItemFlags flags = 0;
            if (first_frame && !options.first_tab.empty() && starts_with_ignoring_case(tab.name, options.first_tab)) {
                flags |= ImGuiTabItemFlags_SetSelected;
            }
            if (ImGui::BeginTabItem(tab.name, nullptr, flags)) {
                // Each tab scrolls on its own.
                ImGui::BeginChild("content", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None,
                                  ImGuiWindowFlags_HorizontalScrollbar);
                tab.draw();
                ImGui::EndChild();
                ImGui::EndTabItem();
            }
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
}

}  // namespace

int main(int argc, char** argv) {
    const Options options = parse_options(argc, argv);

    // Load ICU's data up front so that a broken data library is reported
    // here and not as a confusing error inside some demo.
    UErrorCode status = U_ZERO_ERROR;
    u_init(&status);
    if (U_FAILURE(status)) {
        std::fprintf(stderr, "u_init failed: %s\n", u_errorName(status));
        return 1;
    }

    glfwSetErrorCallback([](int code, const char* text) { std::fprintf(stderr, "GLFW error %d: %s\n", code, text); });
    if (!glfwInit()) {
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);      // required on macOS
    if (options.hidden) {
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    }
    GLFWwindow* window = glfwCreateWindow(1360, 860, "icu4c-showcase", nullptr, nullptr);
    if (window == nullptr) {
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    // glad2: load the OpenGL 3.3 core functions through GLFW.
    if (gladLoadGL(glfwGetProcAddress) == 0) {
        std::fprintf(stderr, "failed to load OpenGL\n");
        return 1;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;       // no imgui.ini next to the executable
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330 core");

    app::load_fonts(options.font_dir, 18.0f);

    int frame = 0;
    int exit_code = 0;
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        draw_main_window(options, frame == 0);

        ImGui::Render();
        int width = 0, height = 0;
        glfwGetFramebufferSize(window, &width, &height);
        glViewport(0, 0, width, height);
        glClearColor(0.10f, 0.10f, 0.11f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        ++frame;
        if (options.frames > 0 && frame >= options.frames) {
            if (!options.screenshot.empty() && !save_screenshot(options.screenshot, width, height)) {
                std::fprintf(stderr, "could not write %s\n", options.screenshot.c_str());
                exit_code = 1;
            }
            glfwSetWindowShouldClose(window, GLFW_TRUE);
        }
        glfwSwapBuffers(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    u_cleanup();
    return exit_code;
}
