# Dear ImGui GLFW Viewport Edge Repro

Small GLFW/OpenGL repro for an ImGui docking multi-viewport position mismatch
when the window manager clamps a detached viewport to a monitor edge.

The CMake target compiles Dear ImGui sources directly into the executable,
matching the integration style Dear ImGui recommends for examples and user
projects. Pass an unpacked Dear ImGui source tree with `IMGUI_SOURCE_DIR`.
If GLFW is not installed in a default CMake search path, pass its install
prefix through `CMAKE_PREFIX_PATH`.

## Build

```sh
cmake -S . \
      -B /tmp/imgui_viewport_edge_repro_build \
      -DIMGUI_SOURCE_DIR=/path/to/imgui \
      -DCMAKE_PREFIX_PATH=/path/to/glfw/prefix
cmake --build /tmp/imgui_viewport_edge_repro_build -j"$(nproc)"
```

`IMGUI_SOURCE_DIR` may point at an unmodified Dear ImGui checkout or a branch
containing a candidate fix. The app builds:

- `imgui.cpp`
- `imgui_draw.cpp`
- `imgui_tables.cpp`
- `imgui_widgets.cpp`
- `backends/imgui_impl_glfw.cpp`
- `backends/imgui_impl_opengl3.cpp`

## Run

```sh
/tmp/imgui_viewport_edge_repro_build/imgui_viewport_edge_repro
```

## Reproduce

1. Leave `Apply platform position sync workaround` unchecked.
2. Click `Spawn / reset detached viewport`.
3. Click one of the clamp buttons, especially `Request bottom-edge clamp`.
4. Compare `Cached viewport pos` to `GLFW platform pos`.
5. Drag the detached window at the edge and observe mouse hover/click offset.

With the affected GLFW backend on Linux/X11, the cached ImGui viewport position
can diverge from the actual GLFW platform window position when the window
manager clamps the requested position. Hit-testing and rendering then appear
offset until the viewport is moved back into an accepted position.

With a fixed backend, the mismatch should clear without enabling the local
workaround.

## Optional Reference Toggle

`Apply platform position sync workaround` intentionally uses `imgui_internal.h`
to demonstrate the expected corrected behavior in the same binary. It is not
intended as the upstream fix; it is only a comparison aid for the repro.

The control UI is hosted in the main viewport. The test window uses
`ImGuiViewportFlags_NoAutoMerge` through `ImGuiWindowClass` so it becomes a
secondary platform viewport without forcing every other window to pop out too.
