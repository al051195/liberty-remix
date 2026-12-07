cmake_minimum_required(VERSION 3.25)
project(liberty_pro_max LANGUAGES C CXX)
if(APPLE)
  enable_language(OBJCXX)  # the Mac launcher (src/launcher_mac.mm)
endif()

set(CMAKE_CXX_STANDARD 20)
# iPad: the runtime's dylibs go into the app's Frameworks.
if(CMAKE_SYSTEM_NAME MATCHES "^(iOS|tvOS)$")
  set(CMAKE_BUILD_WITH_INSTALL_RPATH ON)
  set(CMAKE_INSTALL_RPATH "@executable_path/Frameworks")
  set(CMAKE_INSTALL_NAME_DIR "@rpath")
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# x86recomp's runtime and HLE modules are shared libraries: rebuilding one
# does not relink the game.
set(CMAKE_LINK_DEPENDS_NO_SHARED ON)

# x86recomp: the lifter, x87 model and runtime (vendor/x86recomp, the
# commit pinned in X86RECOMP, on Awis13/x86recomp's `liberty` branch).
set(X86RECOMP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/x86recomp"
    CACHE PATH "x86recomp source tree")
set(DXVK_NATIVE_DIR "" CACHE PATH "dxvk-native install prefix (opt-in d3d9 backend)")

enable_testing()
# GTA IV's lifted code: ThinLTO, and SSE arithmetic as the host's (no
# NaN-exact checks: the game reads neither NaN payloads nor MXCSR flags).
# Both measured: 58-69 -> 71-83 fps on the benchmark street with PGO.
set(RECOMP_LTO ON CACHE BOOL "ThinLTO of lifted code")
set(RECOMP_SSE_HOST ON CACHE BOOL "Host SSE arithmetic in lifted code")
add_subdirectory("${X86RECOMP_DIR}" x86recomp)

# The game: runtime + HLE + lifted code (generated/, produced by
# recomp_lift from the user's own install; see README.md).
recomp_add_lifted(gtaiv_lifted "${CMAKE_CURRENT_SOURCE_DIR}/generated")
if(TARGET gtaiv_lifted)
  add_executable(gtaiv src/main.cpp src/game_args.cpp src/language.cpp src/paul.cpp src/integrity.cpp src/diagnostics.cpp src/widescreen.cpp src/crt_math.cpp
    src/bench.cpp src/fixes.cpp src/jobs.cpp src/options.cpp src/perf.cpp src/episodes.cpp src/mods.cpp src/threads.cpp src/native.cpp src/pad_icons.cpp
    src/saves.cpp
    src/pad_feedback.cpp
    src/spatial_audio.cpp
    src/rt_cascades.cpp
    src/rt_lights.cpp
    src/siren_lights.cpp
    src/community_fixes.cpp
    src/bloom_menu.cpp
    src/cjk_font.cpp
    src/high_fps_fixes.cpp
    src/update_folder.cpp
    src/ff_shaders.cpp
    src/coronas.cpp
    src/camera_controls.cpp src/shadows_lights.cpp src/render_misc.cpp src/gameplay_misc.cpp src/stability.cpp src/vehicles_misc.cpp
    src/camera_controls2.cpp src/tree_shadows.cpp src/render_misc2.cpp src/ff_timecycext.cpp src/gameplay_misc2.cpp src/stability2.cpp
    $<TARGET_OBJECTS:gtaiv_lifted>)
  if(RECOMP_LTO)
    # (The lifted code's -mcpu travels in its bitcode.)
    target_link_options(gtaiv PRIVATE -flto=thin "LINKER:-cache_path_lto,${CMAKE_BINARY_DIR}/lto-cache")
  endif()
  if(RECOMP_PGO STREQUAL "generate")
    target_link_options(gtaiv PRIVATE -fprofile-instr-generate)
    target_compile_definitions(gtaiv PRIVATE GTAIV_PGO_GENERATE)
  endif()
  # The game's hot functions translated to C++ by tools/x86n.py from the
  # player's GTAIV.exe (tools/lift.sh writes them to generated/native/).
  target_include_directories(gtaiv PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/generated")
  target_sources(gtaiv PRIVATE src/achievements.cpp src/achievement_runtime.cpp)
  if(APPLE)
    target_sources(gtaiv PRIVATE src/achievement_overlay.mm)
    target_link_libraries(gtaiv PRIVATE
      "-framework CoreText" "-framework CoreGraphics" "-framework AudioToolbox")
  endif()
  target_link_libraries(gtaiv PRIVATE recomp_runtime recomp_dsound recomp_bink
                        recomp_dinput8 recomp_xinput recomp_d3d9 recomp_xlive
                        recomp_dbghelp recomp_wmvcore
                        recomp_gfx)  # gfx::ExactTargetScope, which src/fixes.cpp holds
  set_target_properties(gtaiv PROPERTIES ENABLE_EXPORTS ON)  # names in fault backtraces
  if(APPLE)
    # The system's preferred languages (main.cpp).
    target_link_libraries(gtaiv PRIVATE "-framework CoreFoundation")
  endif()
  if(RECOMP_IOS)
    # The .app with its Info.plist; tools/ios_bundle.sh adds the runtime
    # dylibs (Frameworks/), the icon, and signs it. The game's files go into
    # its Documents over the cable (tools/ios_push_game.py).
    if(CMAKE_SYSTEM_NAME STREQUAL "tvOS")
      set(GTAIV_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/port/ios/Info-tvOS.plist")
    else()
      set(GTAIV_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/port/ios/Info.plist")
    endif()
    set_target_properties(gtaiv PROPERTIES
      MACOSX_BUNDLE ON
      MACOSX_BUNDLE_INFO_PLIST "${GTAIV_INFO_PLIST}"
      INSTALL_RPATH "@executable_path/Frameworks"
      BUILD_WITH_INSTALL_RPATH ON)
    # The settings screen before the game (Objective-C++, ARC).
    if(CMAKE_SYSTEM_NAME STREQUAL "tvOS")
      target_sources(gtaiv PRIVATE src/launcher_tvos.mm)
      set_source_files_properties(src/launcher_tvos.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    else()
      target_sources(gtaiv PRIVATE src/launcher_ios.mm)
      set_source_files_properties(src/launcher_ios.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    endif()
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "tvOS")  # saves through iCloud Drive (tvOS has none)
      target_sources(gtaiv PRIVATE src/save_cloud.mm src/touch_ios.mm)
      set_source_files_properties(src/save_cloud.mm src/touch_ios.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
      target_link_libraries(gtaiv PRIVATE "-framework QuartzCore")
    endif()
    target_link_libraries(gtaiv PRIVATE "-framework UIKit" "-framework Foundation" "-framework CoreGraphics")
  elseif(APPLE)
    # The app's launcher window (Objective-C++, ARC).
    target_sources(gtaiv PRIVATE src/launcher_mac.mm src/save_sync_mac.mm src/save_cloud.mm)
    set_source_files_properties(src/launcher_mac.mm src/save_sync_mac.mm src/save_cloud.mm
                                PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(gtaiv PRIVATE "-framework AppKit" "-framework Metal")  # Metal: runtime/gfx/rt_support.h
    # "Liberty Pro Max.app" next to the plain executable: a bundle that says
    # it is a game (macos/Info.plist), so that macOS turns Game Mode on
    # while it runs full screen in front. Its executable is the same build;
    # x86recomp's libraries go in Contents/Frameworks so the app can be
    # copied to /Applications. Signed (ad hoc) together with the bundle.
    # Its icon is out/icons/AppIcon.icns when that has been made
    # (tools/make_ios_icon.py --mac, from the player's game files).
    set_property(TARGET gtaiv APPEND PROPERTY BUILD_RPATH "@executable_path/../Frameworks")
    set(app "${CMAKE_BINARY_DIR}/Liberty Pro Max.app")
    add_custom_command(TARGET gtaiv POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E make_directory "${app}/Contents/MacOS" "${app}/Contents/Frameworks"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/macos/Info.plist"
              "${app}/Contents/Info.plist"
      # (Removed first: a running copy keeps its file.)
      COMMAND ${CMAKE_COMMAND} -E rm -f "${app}/Contents/MacOS/gtaiv"
      COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:gtaiv>" "${app}/Contents/MacOS/gtaiv"
      COMMAND sh -c "cp -f '${CMAKE_BINARY_DIR}'/x86recomp/*.dylib '${app}/Contents/Frameworks/' && codesign --force --sign - '${app}/Contents/Frameworks/'*.dylib"
      COMMAND sh -c "[ ! -f '${CMAKE_CURRENT_SOURCE_DIR}/out/icons/AppIcon.icns' ] || { mkdir -p '${app}/Contents/Resources' && cp -f '${CMAKE_CURRENT_SOURCE_DIR}/out/icons/AppIcon.icns' '${app}/Contents/Resources/'; }"
      COMMAND codesign --force --sign - "${app}"
      VERBATIM)
  endif()
endif()

# Opt-in unit tests of the port's plain C++ (no game files needed):
# cmake -DGTAIV_TESTS=ON, then ctest.
option(GTAIV_TESTS "Build the port's unit tests" OFF)
if(GTAIV_TESTS AND NOT RECOMP_IOS)
  add_executable(gtaiv_game_args_test tests/game_args_test.cpp src/game_args.cpp)
  target_include_directories(gtaiv_game_args_test PRIVATE src)
  add_test(NAME game_args COMMAND gtaiv_game_args_test)
  add_executable(gtaiv_first_menu_test tests/first_menu_test.cpp)
  target_include_directories(gtaiv_first_menu_test PRIVATE src)
  add_test(NAME first_menu COMMAND gtaiv_first_menu_test)
  if(APPLE)
    add_executable(gtaiv_launcher_shader_preparation_test tests/launcher_shader_preparation_test.mm)
    target_include_directories(gtaiv_launcher_shader_preparation_test PRIVATE src)
    target_compile_options(gtaiv_launcher_shader_preparation_test PRIVATE -fobjc-arc -std=c++20)
    target_link_libraries(gtaiv_launcher_shader_preparation_test PRIVATE recomp_gfx "-framework Foundation" "-framework Metal")
    add_test(NAME launcher_shader_preparation COMMAND gtaiv_launcher_shader_preparation_test)
    set_tests_properties(launcher_shader_preparation PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 30)
  endif()
  add_executable(gtaiv_save_paths_test tests/save_paths_test.cpp)
  target_include_directories(gtaiv_save_paths_test PRIVATE src)
  add_test(NAME save_paths COMMAND gtaiv_save_paths_test)
  add_executable(gtaiv_save_file_test tests/save_file_test.cpp)
  target_include_directories(gtaiv_save_file_test PRIVATE src)
  # Reads past a buffer's end fail the test (not with MSVC).
  if(NOT MSVC)
    target_compile_options(gtaiv_save_file_test PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=undefined)
    target_link_options(gtaiv_save_file_test PRIVATE -fsanitize=address,undefined)
  endif()
  add_test(NAME save_file COMMAND gtaiv_save_file_test)
  add_executable(gtaiv_night_shadow_slots_test tests/night_shadow_slots_test.cpp)
  target_include_directories(gtaiv_night_shadow_slots_test PRIVATE src)
  target_compile_features(gtaiv_night_shadow_slots_test PRIVATE cxx_std_20)
  add_test(NAME night_shadow_slots COMMAND gtaiv_night_shadow_slots_test)
  add_executable(gtaiv_language_test tests/language_test.cpp)
  target_include_directories(gtaiv_language_test PRIVATE src)
  add_test(NAME language COMMAND gtaiv_language_test)
  add_executable(gtaiv_title_artwork_test tests/title_artwork_test.cpp)
  target_include_directories(gtaiv_title_artwork_test PRIVATE src)
  add_test(NAME title_artwork COMMAND gtaiv_title_artwork_test)
  add_executable(gtaiv_water_surface_test tests/water_surface_test.cpp)
  target_include_directories(gtaiv_water_surface_test PRIVATE src)
  add_test(NAME water_surface COMMAND gtaiv_water_surface_test)
  # (With x86recomp's pad_effects.h, a plain header.)
  add_executable(gtaiv_pad_feedback_test tests/pad_feedback_test.cpp)
  target_include_directories(gtaiv_pad_feedback_test PRIVATE src "${X86RECOMP_DIR}/src")
  add_test(NAME pad_feedback COMMAND gtaiv_pad_feedback_test)
  add_executable(gtaiv_spatial_audio_test tests/spatial_audio_test.cpp)
  target_include_directories(gtaiv_spatial_audio_test PRIVATE src)
  add_test(NAME spatial_audio COMMAND gtaiv_spatial_audio_test)
  add_executable(gtaiv_achievements_test tests/achievements_test.cpp src/achievements.cpp)
  target_include_directories(gtaiv_achievements_test PRIVATE src)
  target_compile_features(gtaiv_achievements_test PRIVATE cxx_std_20)
  if(NOT MSVC)
    target_compile_options(gtaiv_achievements_test PRIVATE -Wall -Wextra)
  endif()
  add_test(NAME achievements COMMAND gtaiv_achievements_test)
  add_executable(gtaiv_episode_files_test tests/episode_files_test.cpp)
  target_include_directories(gtaiv_episode_files_test PRIVATE src)
  add_test(NAME episode_files COMMAND gtaiv_episode_files_test)
  # Ray tracing: the shaders' patches, the lights, the cascades (on synthetic
  # shaders; on the game's own with GTAIV_GAME_DIR set).
  # The sun pass's patch for ray-traced shadows (src/sun_shadow_tokens.h), on
  # a synthetic shader; on the game's own with GTAIV_GAME_DIR set.
  add_executable(gtaiv_sun_shadow_test tests/sun_shadow_test.cpp)
  target_include_directories(gtaiv_sun_shadow_test PRIVATE src "${X86RECOMP_DIR}/src")
  target_link_libraries(gtaiv_sun_shadow_test PRIVATE recomp_hlsl)
  add_test(NAME sun_shadow COMMAND gtaiv_sun_shadow_test)
  # The forward shaders' cascade lookup replaced by a ray-traced shadow's read
  # (src/forward_shadow_tokens.h), on a synthetic shader; on the game's own
  # (all six folders, after the sun pass's patch) with GTAIV_GAME_DIR set.
  add_executable(gtaiv_forward_shadow_test tests/forward_shadow_test.cpp)
  target_include_directories(gtaiv_forward_shadow_test PRIVATE src "${X86RECOMP_DIR}/src")
  target_link_libraries(gtaiv_forward_shadow_test PRIVATE recomp_hlsl)
  add_test(NAME forward_shadow COMMAND gtaiv_forward_shadow_test)
  # The forward shaders' local lights shadowed by rays
  # (src/forward_light_tokens.h), on a synthetic shader; on the game's own
  # (all six folders, in the hook's order) with GTAIV_GAME_DIR set.
  add_executable(gtaiv_forward_light_test tests/forward_light_test.cpp)
  target_include_directories(gtaiv_forward_light_test PRIVATE src "${X86RECOMP_DIR}/src")
  target_link_libraries(gtaiv_forward_light_test PRIVATE recomp_hlsl)
  add_test(NAME forward_light COMMAND gtaiv_forward_light_test)
  # The shadowed light volumes reading their light's ray-traced shadow mask
  # (src/light_shadow_tokens.h), on a synthetic shader; on the game's own
  # (with the sun's and the reflections' patches) with GTAIV_GAME_DIR set.
  add_executable(gtaiv_light_shadow_test tests/light_shadow_test.cpp)
  target_include_directories(gtaiv_light_shadow_test PRIVATE src "${X86RECOMP_DIR}/src")
  target_link_libraries(gtaiv_light_shadow_test PRIVATE recomp_hlsl)
  add_test(NAME light_shadow COMMAND gtaiv_light_shadow_test)
  # The lighting's reflection term blended with ray-traced reflections
  # (src/reflection_tokens.h), on a synthetic shader; on the game's own with
  # GTAIV_GAME_DIR set.
  add_executable(gtaiv_reflection_test tests/reflection_test.cpp)
  target_include_directories(gtaiv_reflection_test PRIVATE src "${X86RECOMP_DIR}/src")
  target_link_libraries(gtaiv_reflection_test PRIVATE recomp_hlsl)
  add_test(NAME reflection COMMAND gtaiv_reflection_test)
  # occlusion_test: the sun pass's ambient times the traced occlusion
  # (src/occlusion_tokens.h; the game's shaders with GTAIV_GAME_DIR).
  add_executable(gtaiv_occlusion_test tests/occlusion_test.cpp)
  target_include_directories(gtaiv_occlusion_test PRIVATE src "${X86RECOMP_DIR}/src")
  target_compile_features(gtaiv_occlusion_test PRIVATE cxx_std_20)
  target_link_libraries(gtaiv_occlusion_test PRIVATE recomp_hlsl)
  add_test(NAME occlusion COMMAND gtaiv_occlusion_test)
  # The shaders that take part in MetalFX's denoising of the lit scene
  # (src/denoise_tokens.h), on synthetic shaders; on the game's own with
  # GTAIV_GAME_DIR set.
  add_executable(gtaiv_denoise_test tests/denoise_test.cpp)
  target_include_directories(gtaiv_denoise_test PRIVATE src "${X86RECOMP_DIR}/src")
  target_link_libraries(gtaiv_denoise_test PRIVATE recomp_hlsl)
  add_test(NAME denoise COMMAND gtaiv_denoise_test)
  # Vehicle glass tracing its own reflections (src/vehglass_tokens.h), on a
  # synthetic shader; on the game's own with GTAIV_GAME_DIR set.
  add_executable(gtaiv_vehglass_test tests/vehglass_test.cpp)
  target_include_directories(gtaiv_vehglass_test PRIVATE src "${X86RECOMP_DIR}/src")
  target_link_libraries(gtaiv_vehglass_test PRIVATE recomp_hlsl)
  add_test(NAME vehglass COMMAND gtaiv_vehglass_test)
  # Which shadow cascades are drawn with ray-traced sun shadows
  # (src/rt_cascades.h): the mode, the decision, the far cascade's turns, the
  # entity lists left out, GTAIV_RT_GAME_SHADOWS's default.
  add_executable(gtaiv_rt_cascades_test tests/rt_cascades_test.cpp)
  target_include_directories(gtaiv_rt_cascades_test PRIVATE src)
  add_test(NAME rt_cascades COMMAND gtaiv_rt_cascades_test)
  # The game's light records as the renderer gets them (src/rt_lights.h):
  # points, spots and their cones, what is left out, the flags, the key, the
  # count.
  add_executable(gtaiv_rt_lights_test tests/rt_lights_test.cpp)
  target_include_directories(gtaiv_rt_lights_test PRIVATE src "${X86RECOMP_DIR}/src")
  add_test(NAME rt_lights COMMAND gtaiv_rt_lights_test)
  # What the game culls while shadows are ray traced (src/rt_anticull.h): the
  # near rule of the sphere test.
  add_executable(gtaiv_rt_anticull_test tests/rt_anticull_test.cpp)
  target_include_directories(gtaiv_rt_anticull_test PRIVATE src)
  add_test(NAME rt_anticull COMMAND gtaiv_rt_anticull_test)
  # The local lights the renderer lights itself (src/light_volume_tokens.h):
  # the pixel classes and models; with GTAIV_GAME_DIR, the deferred
  # lighting's shaders taken and its light volumes marked.
  add_executable(gtaiv_light_volume_test tests/light_volume_test.cpp)
  target_include_directories(gtaiv_light_volume_test PRIVATE src "${X86RECOMP_DIR}/src")
  add_test(NAME light_volume COMMAND gtaiv_light_volume_test)
  # The timecycle's natural colour filter (src/colour_filter.h).
  add_executable(gtaiv_colour_filter_test tests/colour_filter_test.cpp)
  target_include_directories(gtaiv_colour_filter_test PRIVATE src)
  add_test(NAME colour_filter COMMAND gtaiv_colour_filter_test)
  # A siren bulb's light (src/siren_lights.h).
  add_executable(gtaiv_siren_lights_test tests/siren_lights_test.cpp)
  target_include_directories(gtaiv_siren_lights_test PRIVATE src)
  add_test(NAME siren_lights COMMAND gtaiv_siren_lights_test)
  # The tools' Python tests (tests/test_*.py), so that ctest runs them too.
  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_FOUND)
    add_test(NAME python_tools COMMAND ${Python3_EXECUTABLE} -m unittest discover -s ${CMAKE_SOURCE_DIR}/tests)
  endif()
  if(APPLE)
    add_executable(gtaiv_launcher_options_test tests/launcher_options_test.mm)
    target_include_directories(gtaiv_launcher_options_test PRIVATE src)
    target_compile_options(gtaiv_launcher_options_test PRIVATE -fobjc-arc)
    target_link_libraries(gtaiv_launcher_options_test PRIVATE "-framework Foundation")
    add_test(NAME launcher_options COMMAND gtaiv_launcher_options_test)
    add_executable(gtaiv_launcher_mobile_options_test tests/launcher_mobile_options_test.mm)
    target_include_directories(gtaiv_launcher_mobile_options_test PRIVATE src)
    target_compile_options(gtaiv_launcher_mobile_options_test PRIVATE -fobjc-arc -std=c++20)
    target_link_libraries(gtaiv_launcher_mobile_options_test PRIVATE "-framework Foundation")
    add_test(NAME launcher_mobile_options COMMAND gtaiv_launcher_mobile_options_test)
  endif()
endif()

# Opt-in native application-loop regression tests.
option(GTAIV_LAUNCHER_TESTS "Build macOS launcher integration tests" OFF)
if(APPLE AND NOT RECOMP_IOS AND GTAIV_LAUNCHER_TESTS)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  add_executable(gtaiv_launcher_quit_test tests/launcher_quit_test.mm)
  target_include_directories(gtaiv_launcher_quit_test PRIVATE src)
  target_compile_options(gtaiv_launcher_quit_test PRIVATE -fobjc-arc)
  target_link_libraries(gtaiv_launcher_quit_test PRIVATE "-framework AppKit")
  foreach(action keyboard dock window)
    add_test(NAME launcher_quit_${action}
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/launcher_quit_test.py"
        "$<TARGET_FILE:gtaiv_launcher_quit_test>" ${action})
    set_tests_properties(launcher_quit_${action} PROPERTIES TIMEOUT 15 RUN_SERIAL TRUE)
  endforeach()
endif()
