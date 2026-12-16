# All native examples supported by the Windows Full Profile C ABI facade. In the
# repository these paths resolve to the canonical examples/native tree; release
# packages contain a source snapshot under cpp_wrapper/examples/native so the
# exact same native targets remain independently buildable after extraction.
# Top-level apps registered further down (_kui_cpp_app_compat_sources) ship the
# same way under cpp_wrapper/examples/apps/<name>/, migrated API tours
# (_kui_cpp_tour_compat_sources) under cpp_wrapper/examples/api_tours/<topic>/,
# migrated quickstarts (_kui_cpp_quickstart_compat_sources) under
# cpp_wrapper/examples/quickstart/<NN_name>/.
set(_kui_cpp_native_compat_sources
    native/html/01_box_model/main.cpp
    native/html/02_flexbox/main.cpp
    native/html/03_grid_layout/main.cpp
    native/html/04_css_styling/main.cpp
    native/html/05_typography/main.cpp
    native/html/06_images/main.cpp
    native/html/07_transitions/main.cpp
    native/html/08_timer_animation/main.cpp
    native/html/09_forms/main.cpp
    native/html/10_positioning/main.cpp
    native/html/11_gradients/main.cpp
    native/html/12_shadows/main.cpp
    native/html/13_pseudo_elements/main.cpp
    native/html/14_hover_states/main.cpp
    native/html/15_scroll/main.cpp
    native/html/16_css_variables/main.cpp
    native/html/17_tables/main.cpp
    native/html/18_lists/main.cpp
    native/html/19_transforms/main.cpp
    native/html/20_overflow/main.cpp
    native/html/21_html_loader/main.cpp

    native/advanced/01_dom_manipulation/main.cpp
    native/advanced/02_event_handling/main.cpp
    native/advanced/03_class_toggling/main.cpp
    native/advanced/06_theme_switching/main.cpp
    native/advanced/08_inner_html/main.cpp
    native/advanced/09_querySelector/main.cpp
    native/advanced/10_data_attributes/main.cpp

    native/component/01_tabs/main.cpp
    native/component/02_accordion/main.cpp
    native/component/03_modal/main.cpp
    native/component/04_tooltip_comp/main.cpp
    native/component/05_breadcrumb/main.cpp
    native/component/06_pagination/main.cpp
    native/component/07_progress_bar/main.cpp
    native/component/08_tag_input/main.cpp
    native/component/09_tree_view/main.cpp
    native/component/10_list_view/main.cpp

    native/layout/01_block_flow/main.cpp
    native/layout/02_inline_flow/main.cpp
    native/layout/03_float_clear/main.cpp
    native/layout/04_multi_column/main.cpp
    native/layout/05_aspect_ratio/main.cpp
    native/layout/06_min_max_sizes/main.cpp
    native/layout/07_calc_values/main.cpp
    native/layout/08_percentage_sizing/main.cpp
    native/layout/09_auto_margins/main.cpp
    native/layout/10_writing_mode/main.cpp
    native/layout/11_direction_rtl/main.cpp
    native/layout/12_nested_flex_grid/main.cpp

    native/effects/01_css_filters/main.cpp
    native/effects/02_blend_modes/main.cpp
    native/effects/03_backdrop_filter/main.cpp
    native/effects/04_clip_path/main.cpp
    native/effects/05_opacity_layers/main.cpp
    native/effects/06_border_image/main.cpp
    native/effects/07_outline/main.cpp
    native/effects/08_background_blend/main.cpp

    native/animation/01_keyframes/main.cpp
    native/animation/02_transition_timing/main.cpp
    native/animation/04_transition_all/main.cpp
    native/animation/05_animation_delay/main.cpp
    native/animation/06_animation_fill/main.cpp
    native/animation/07_animation_iteration/main.cpp
    native/animation/08_transform_animation/main.cpp

    native/styling/01_border_radius/main.cpp
    native/styling/02_font_stacks/main.cpp
    native/styling/03_color_formats/main.cpp
    native/styling/04_cursor_styles/main.cpp
    native/styling/05_visibility/main.cpp
    native/styling/06_z_index/main.cpp
    native/styling/07_word_wrap/main.cpp
    native/styling/08_counter_css/main.cpp
    native/styling/09_media_queries/main.cpp
    native/styling/10_supports_rule/main.cpp
    native/styling/11_import_rule/main.cpp
    native/styling/12_scoped_styles/main.cpp

    native/showcase/01_dashboard/main.cpp
    native/showcase/02_chat_app/main.cpp
    native/showcase/03_file_browser/main.cpp
    native/showcase/04_settings_page/main.cpp
    native/showcase/05_login_form/main.cpp
    native/showcase/06_kanban_board/main.cpp
    native/showcase/07_music_player/main.cpp
    native/showcase/08_game_ui/main.cpp

    native/a11y/01_semantic_html/main.cpp
    native/a11y/02_aria_roles/main.cpp
    native/a11y/03_focus_management/main.cpp
    native/a11y/04_keyboard_nav/main.cpp

    native/frameless/01_basic_frameless/main.cpp
    native/frameless/02_transparent_window/main.cpp
    native/frameless/03_always_on_top/main.cpp

    native/multiwindow/01_two_windows/main.cpp
    native/multiwindow/02_parent_child/main.cpp
    native/multiwindow/03_window_messaging/main.cpp
    native/multiwindow/04_window_positions/main.cpp

    native/platform/01_window_resize/main.cpp
    native/platform/02_dpi_scaling/main.cpp
    native/platform/06_timer_intervals/main.cpp

    native/devtools/01_console_log/main.cpp
    native/devtools/02_inspector/main.cpp
    native/devtools/03_hot_reload/main.cpp
    native/devtools/04_element_highlight/main.cpp
    native/devtools/05_performance/main.cpp
    native/devtools/06_network_panel/main.cpp

    native/3d_engine/01_hello_triangle/main.cpp
    native/3d_engine/02_rotating_cube/main.cpp
    native/3d_engine/03_lighting/main.cpp
    native/3d_engine/04_texture_mapping/main.cpp
    native/3d_engine/05_camera_orbit/main.cpp
    native/3d_engine/06_multiple_objects/main.cpp
    native/3d_engine/07_skybox/main.cpp
    native/3d_engine/08_shadows/main.cpp
    native/3d_engine/09_particles/main.cpp
    native/3d_engine/10_physics_basic/main.cpp
    native/3d_engine/11_physics_rigid_body/main.cpp
    native/3d_engine/12_physics_collision/main.cpp
    native/3d_engine/13_ecs_basic/main.cpp
    native/3d_engine/14_ecs_systems/main.cpp
    native/3d_engine/15_ecs_components/main.cpp
    native/3d_engine/16_scene_graph/main.cpp
    native/3d_engine/17_model_loading/main.cpp
    native/3d_engine/18_animation_skeletal/main.cpp
    native/3d_engine/19_post_processing/main.cpp
    native/3d_engine/20_pbr_materials/main.cpp
    native/3d_engine/21_terrain/main.cpp
    native/3d_engine/22_instancing/main.cpp
    native/3d_engine/23_html_3d_overlay/main.cpp
    native/3d_engine/24_raycast/main.cpp
    native/3d_engine/25_constraints/main.cpp
    native/3d_engine/26_debug_draw/main.cpp

    native/advanced/04_custom_element/main.cpp
    native/advanced/05_virtual_list/main.cpp
    native/advanced/07_computed_styles/main.cpp
    native/animation/03_lottie_player/main.cpp
    native/canvas2d/01_basic_drawing/main.cpp
    native/canvas2d/02_image_painting/main.cpp
    native/canvas2d/03_chart_renderer/main.cpp
    native/canvas2d/04_animation/main.cpp
    native/canvas2d/05_path_drawing/main.cpp
    native/component/11_anchored_popup/main.cpp
    native/component/12_tooltip_and_tabindex/main.cpp
    native/devtools/07_multi_target_discovery/main.cpp

    native/extension/01_hello_extension/main.cpp
    native/extension/02_custom_tag/main.cpp
    native/extension/03_style_injection/main.cpp
    native/extension/04_dom_observer/main.cpp
    native/extension/05_toolbar/main.cpp
    native/extension/06_notification/main.cpp
    native/extension/07_data_table/main.cpp
    native/extension/08_chart_widget/main.cpp
    native/extension/09_spectrum_visualizer/main.cpp
    native/extension/10_kui_editor/main.cpp
    native/extension/11_kui_editor_m1_demo/main.cpp
    native/extension/12_kui_editor_lsp_demo/main.cpp
    native/extension/13_kui_editor_m3_demo/main.cpp
    native/extension/14_kui_editor_large_file_demo/main.cpp
    native/extension/15_kui_editor_inline_diff_demo/main.cpp
    native/extension/16_kui_editor_autocomplete/main.cpp
    native/extension/17_kui_editor_minimap_scroll/main.cpp
    native/extension/18_kui_editor_syntax_highlight/main.cpp

    native/frameless/04_round_corners/main.cpp
    native/html/22_input_pickers/main.cpp
    native/html/23_print_pdf/main.cpp
    native/html/24_web_fonts/main.cpp
    native/media/01_audio_player/main.cpp
    native/media/02_video_player/main.cpp
    native/media/03_media_controls/main.cpp
    native/network/01_http_fetch/main.cpp
    native/network/02_async_request/main.cpp
    native/platform/03_clipboard/main.cpp
    native/platform/04_file_dialog/main.cpp
    native/platform/05_system_info/main.cpp
    native/platform/07_window_events/main.cpp
    native/platform/08_file_drag_drop/main.cpp
    native/script/01_lua_hello/main.cpp
    native/script/02_lua_dom/main.cpp
    native/script/03_lua_events/main.cpp
    native/script/04_lua_animation/main.cpp
    native/script/05_lua_data/main.cpp
    native/webgl/01_triangle/main.cpp
    native/webgl/02_textured_quad/main.cpp
    native/webgl/03_rotating_cube/main.cpp
    native/webgl/04_instanced_draw/main.cpp
    native/webgl/05_framebuffer/main.cpp
    native/webgl/06_shader_uniform/main.cpp
    native/webgl/07_gl_commands/main.cpp
    native/webgl/08_shader_edit/main.cpp
    native/webgl/09_animated_scene/main.cpp
)

set(KUI_CPP_NATIVE_COMPAT_TARGETS "")
set(KUI_CPP_APP_COMPAT_TARGETS "")
set(KUI_CPP_TOUR_COMPAT_TARGETS "")
set(KUI_CPP_QUICKSTART_COMPAT_TARGETS "")
# native/<group>/<name>/main.cpp -> target kui_cpp_<group>_<name>;
# apps/<name>/main.cpp           -> target kui_cpp_<name>（顶层应用，与原生 C++ 目标 kui_<name> 一一对应）；
# api_tours/<topic>/main.cpp     -> target kui_cpp_api_<topic>（API 巡览，与原生 C++ 目标 kui_api_<topic> 一一对应）；
# quickstart/<NN_name>/main.cpp  -> target kui_cpp_quickstart_<NN_name>（快速示例，与原生 C++ 目标 kui_quickstart_<NN_name> 一一对应）。
function(_kui_cpp_add_native_compat_example _source)
    set(_absolute "${KUI_CPP_NATIVE_EXAMPLES_ROOT}/${_source}")
    if(NOT EXISTS "${_absolute}")
        message(FATAL_ERROR "KUI wrapper example source is missing: ${_absolute}")
    endif()

    string(REGEX REPLACE "^api_tours/" "api/" _name "${_source}")
    string(REGEX REPLACE "^(native|apps)/" "" _name "${_name}")
    string(REGEX REPLACE "/main\\.cpp$" "" _name "${_name}")
    string(REPLACE "/" "_" _name "${_name}")
    set(_target "kui_cpp_${_name}")

    add_executable(${_target} "${_absolute}")
    target_link_libraries(${_target} PRIVATE kui_cpp)
    # The shared example sources use C++20 designated initializers for
    # WindowConfig even though the wrapper itself remains C++17-compatible.
    target_compile_features(${_target} PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(${_target} PRIVATE /utf-8 /W4)
    endif()
    set_target_properties(${_target} PROPERTIES FOLDER "KUI C++ Wrapper Examples")
    if(_source MATCHES "^apps/")
        set(KUI_CPP_APP_COMPAT_TARGETS ${KUI_CPP_APP_COMPAT_TARGETS} ${_target} PARENT_SCOPE)
    elseif(_source MATCHES "^api_tours/")
        set(KUI_CPP_TOUR_COMPAT_TARGETS ${KUI_CPP_TOUR_COMPAT_TARGETS} ${_target} PARENT_SCOPE)
    elseif(_source MATCHES "^quickstart/")
        set(KUI_CPP_QUICKSTART_COMPAT_TARGETS ${KUI_CPP_QUICKSTART_COMPAT_TARGETS} ${_target} PARENT_SCOPE)
    else()
        set(KUI_CPP_NATIVE_COMPAT_TARGETS ${KUI_CPP_NATIVE_COMPAT_TARGETS} ${_target} PARENT_SCOPE)
    endif()

    # 页面形态（示例母版改造 S3）：母版目录里有 page.html 的示例，页面登记下来，末尾统一部署（见下面的 kui_cpp_example_pages）。
    get_filename_component(_source_dir "${_absolute}" DIRECTORY)
    if(EXISTS "${_source_dir}/page.html")
        file(RELATIVE_PATH _entry_id "${KUI_CPP_NATIVE_EXAMPLES_ROOT}" "${_source_dir}")
        set_property(GLOBAL APPEND PROPERTY KUI_CPP_EXAMPLE_PAGE_ENTRIES "${_entry_id}")
        set_property(GLOBAL APPEND PROPERTY KUI_CPP_EXAMPLE_PAGE_TARGETS "${_target}")
    endif()
endfunction()

foreach(_source IN LISTS _kui_cpp_native_compat_sources)
    _kui_cpp_add_native_compat_example("${_source}")
endforeach()

# 数量不在这里写死：包里没有 examples/catalog.json，登记表是手工列表，数量与清单的一致由 scripts/check_example_catalog.py 的
# C10 / C8 和包验收（derived_sdk_checks.py 的 wrapper_example_count()）核对；这里只核对「登记了几个就建出几个目标」。
list(LENGTH _kui_cpp_native_compat_sources _native_source_count)
list(LENGTH KUI_CPP_NATIVE_COMPAT_TARGETS _compat_count)
if(NOT _compat_count EQUAL _native_source_count)
    message(FATAL_ERROR "kui_cpp: ${_native_source_count} native example sources registered, ${_compat_count} targets created")
endif()
message(STATUS "kui_cpp: ${_compat_count} native example sources use the C ABI facade")

# 顶层应用（examples/apps/<名>/main.cpp，示例母版改造 S4 apps 起）：母版本身能同源编译的，在下面加一行就纳入 Wrapper——
# 目标 kui_cpp_<名>、页面与素材照 native 一样部署、清单推出 same_source、Wrapper 包的源码快照只带这里登记的应用、
# 包内计数（scripts/derived_sdk_checks.py 的 wrapper_example_count()）自动把它算进去。数目不写死，以这个列表为准。
# 写法（每行一个，四个空格缩进，路径相对 examples/）：
#     apps/hello_world/main.cpp
set(_kui_cpp_app_compat_sources
    apps/hello_world/main.cpp
    apps/scrollbar_overlay_demo/main.cpp
    apps/themed_select/main.cpp
    apps/virtual_list_example/main.cpp
    apps/frameless_window/main.cpp
    apps/font_awesome_showcase/main.cpp
    apps/css_feature_demo/main.cpp
    apps/tank_game_lua/main.cpp
    apps/tray_icon_example/main.cpp
    apps/multi_window_animation/main.cpp
    apps/markdown_editor/main.cpp
    apps/dashboard/main.cpp
    apps/evergreen_ui/main.cpp
    apps/interop_example/main.cpp
    apps/file_explorer/main.cpp
    apps/media_player/main.cpp
)
foreach(_source IN LISTS _kui_cpp_app_compat_sources)
    _kui_cpp_add_native_compat_example("${_source}")
endforeach()
list(LENGTH _kui_cpp_app_compat_sources _app_source_count)
list(LENGTH KUI_CPP_APP_COMPAT_TARGETS _app_count)
if(NOT _app_count EQUAL _app_source_count)
    message(FATAL_ERROR "kui_cpp: ${_app_source_count} app sources registered, ${_app_count} targets created")
endif()
message(STATUS "kui_cpp: ${_app_count} top-level app sources use the C ABI facade")

# API 巡览（examples/api_tours/<主题>/main.cpp，示例母版改造 S4 api_tours 起每个都是手写母版）：母版 main.cpp 原生 C++ 与 Wrapper
# 同源编译（include ../../native/common/tour_runtime.h 抹平两边差异），新增一个巡览就在下面加一行。目标 kui_cpp_api_<主题>、页面照 native
# 一样部署、清单推出 same_source、Wrapper 包源码快照带这里登记的巡览目录、包内计数（wrapper_example_count()）自动算进去。
# 写法（每行一个，四个空格缩进，路径相对 examples/）：
#     api_tours/style_class/main.cpp
set(_kui_cpp_tour_compat_sources
    api_tours/canvas2d/main.cpp
    api_tours/canvas_gl/main.cpp
    api_tours/data_observers/main.cpp
    api_tours/dom_tree/main.cpp
    api_tours/events/main.cpp
    api_tours/extension_3d/main.cpp
    api_tours/geometry_focus/main.cpp
    api_tours/media_lottie/main.cpp
    api_tours/network_devtools/main.cpp
    api_tours/paint/main.cpp
    api_tours/platform/main.cpp
    api_tours/popups_input/main.cpp
    api_tours/script_webgl/main.cpp
    api_tours/style_class/main.cpp
    api_tours/widgets/main.cpp
    api_tours/window/main.cpp
)
foreach(_source IN LISTS _kui_cpp_tour_compat_sources)
    _kui_cpp_add_native_compat_example("${_source}")
endforeach()
list(LENGTH _kui_cpp_tour_compat_sources _tour_source_count)
list(LENGTH KUI_CPP_TOUR_COMPAT_TARGETS _migrated_tour_count)
if(NOT _migrated_tour_count EQUAL _tour_source_count)
    message(FATAL_ERROR "kui_cpp: ${_tour_source_count} API tour sources registered, ${_migrated_tour_count} targets created")
endif()
message(STATUS "kui_cpp: ${_migrated_tour_count} API tour sources (api_tours) use the C ABI facade")

# 快速示例（examples/quickstart/<NN_名>/main.cpp，示例母版改造 S4 quickstart 起）：单文件、只用公开 API 的母版 main.cpp 原生 C++ 与 Wrapper
# 同源编译，迁一个就在下面加一行。目标 kui_cpp_quickstart_<NN_名>、页面照 native 一样部署（assets/quickstart/<NN_名>/page.html）、清单推出
# same_source、Wrapper 包源码快照带这里登记的快速示例目录、包内计数（wrapper_example_count()）自动算进去。数目不写死，以这个列表为准。
# 写法（每行一个，四个空格缩进，路径相对 examples/）：
#     quickstart/02_window/main.cpp
set(_kui_cpp_quickstart_compat_sources
    quickstart/01_dom_basics/main.cpp
    quickstart/02_window/main.cpp
    quickstart/03_lua_script/main.cpp
    quickstart/04_canvas_webgl/main.cpp
    quickstart/05_custom_element/main.cpp
    quickstart/06_platform_info/main.cpp
    quickstart/07_http_client/main.cpp
    quickstart/08_media_lottie/main.cpp
    quickstart/09_extension_3d/main.cpp
    quickstart/10_pdf_export/main.cpp
    quickstart/11_devtools/main.cpp
)
foreach(_source IN LISTS _kui_cpp_quickstart_compat_sources)
    _kui_cpp_add_native_compat_example("${_source}")
endforeach()
list(LENGTH _kui_cpp_quickstart_compat_sources _quickstart_source_count)
list(LENGTH KUI_CPP_QUICKSTART_COMPAT_TARGETS _quickstart_count)
if(NOT _quickstart_count EQUAL _quickstart_source_count)
    message(FATAL_ERROR "kui_cpp: ${_quickstart_source_count} quickstart sources registered, ${_quickstart_count} targets created")
endif()
message(STATUS "kui_cpp: ${_quickstart_count} quickstart sources use the C ABI facade")

# 页面形态（示例母版改造 S3）：母版 C++ 用 kui::examples::loadExamplePage() 找 assets/<条目 id>/page.html（条目 id = 示例目录相对
# examples/ 的路径）与 assets/_shared/kui-example.css（页面用相对路径引用它）。仓库开发态（examples 根里有 _shared/）在这里把它们
# 部署到可执行文件旁；Wrapper 包里这些文件随 examples/assets 交付，包内自举的程序按「把 examples/assets 放到程序旁」找，不在这里部署。
get_property(_kui_cpp_page_entries GLOBAL PROPERTY KUI_CPP_EXAMPLE_PAGE_ENTRIES)
get_property(_kui_cpp_page_targets GLOBAL PROPERTY KUI_CPP_EXAMPLE_PAGE_TARGETS)
if(_kui_cpp_page_entries AND EXISTS "${KUI_CPP_NATIVE_EXAMPLES_ROOT}/_shared/kui-example.css")
    # 仓库开发态才有 examples/_shared/（包里的源码快照没有，页面随 examples/assets 交付，不走这里）。
    include("${KUI_CPP_NATIVE_EXAMPLES_ROOT}/_shared/kui_example_sidecars.cmake")
    list(GET _kui_cpp_page_targets 0 _kui_cpp_page_anchor)
    set(_kui_cpp_page_root "$<TARGET_FILE_DIR:${_kui_cpp_page_anchor}>/assets")
    add_custom_target(kui_cpp_example_pages ALL
        COMMAND ${CMAKE_COMMAND} -E make_directory "${_kui_cpp_page_root}/_shared"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${KUI_CPP_NATIVE_EXAMPLES_ROOT}/_shared/kui-example.css" "${_kui_cpp_page_root}/_shared/kui-example.css"
        COMMENT "kui_cpp: deploying example pages and the shared style")
    foreach(_entry_id IN LISTS _kui_cpp_page_entries)
        add_custom_command(TARGET kui_cpp_example_pages POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "${_kui_cpp_page_root}/${_entry_id}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${KUI_CPP_NATIVE_EXAMPLES_ROOT}/${_entry_id}/page.html" "${_kui_cpp_page_root}/${_entry_id}/page.html"
            VERBATIM)
        # 页面旁随示例分发的素材（页面 `@import` 的 CSS、`url()` 引用的图片与字体、`<lottie-player src>` 的动画 JSON、`<audio src>` / `<video src>` 的媒体文件）：
        # 页面目录里递归找、保持相对页面目录的路径。与原生 examples/CMakeLists.txt 共用 _shared/kui_example_sidecars.cmake 的
        # kui_example_page_sidecars()（唯一定义在 scripts/example_catalog.py 的 PAGE_SIDECAR_SUFFIXES / page_sidecars()）。
        kui_example_page_sidecars(_kui_cpp_sidecars "${KUI_CPP_NATIVE_EXAMPLES_ROOT}/${_entry_id}")
        foreach(_sidecar IN LISTS _kui_cpp_sidecars)
            get_filename_component(_sidecar_dir "${_entry_id}/${_sidecar}" DIRECTORY)
            add_custom_command(TARGET kui_cpp_example_pages POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E make_directory "${_kui_cpp_page_root}/${_sidecar_dir}"
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${KUI_CPP_NATIVE_EXAMPLES_ROOT}/${_entry_id}/${_sidecar}" "${_kui_cpp_page_root}/${_entry_id}/${_sidecar}"
                VERBATIM)
        endforeach()
    endforeach()
    foreach(_target IN LISTS _kui_cpp_page_targets)
        add_dependencies(${_target} kui_cpp_example_pages)
    endforeach()
endif()
