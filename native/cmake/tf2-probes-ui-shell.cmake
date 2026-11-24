# ---------------------------------------------------------------------------
# UI-02 (2026-11-24): the Direct2D shell layout.
#
# A new module rather than a target added to an existing one because the shell
# is its own domain: the Win32 probes around it (hud, minimap, review) own data
# and drawing that already existed, while this is the geometry UI-03/04/07/15
# will consume. The module is included after tf2-probes-review.cmake and before
# tf2-probes-export.cmake, which stays last because it is the newest domain and
# nothing downstream links it.
#
# Why the probe compiles src/ui_shell_layout.cpp instead of linking tf2_core:
# the same reason tf2-probes-minimap.cmake gives for src/minimap.cpp. The probe
# must fail on the arithmetic alone, so it links the very translation unit the
# product will link and nothing else -- no renderer, no controller, no window.
# The module has no third-party or system dependency: <cmath>, <limits>, and
# the header.
#
# Targets defined here: ui_shell_probe
# ---------------------------------------------------------------------------
add_executable(ui_shell_probe tools/ui_shell_probe.cpp src/ui_shell_layout.cpp)
target_include_directories(ui_shell_probe PRIVATE include)
target_compile_definitions(ui_shell_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
set_target_properties(ui_shell_probe PROPERTIES WIN32_EXECUTABLE OFF)
# ---------------------------------------------------------------------------
