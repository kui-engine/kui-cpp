add_executable(native_extension_15_kui_editor_inline_diff_demo main.cpp)
target_link_libraries(native_extension_15_kui_editor_inline_diff_demo PRIVATE kui)
kui_example_page(native_extension_15_kui_editor_inline_diff_demo)

# 可执行文件旁要有 kui_ext_editor（页面里的 <kui-editor> 是它提供的元素）；单独构建时没有这个目标，就由使用方自己放。
if(TARGET kui_ext_editor)
    add_dependencies(native_extension_15_kui_editor_inline_diff_demo kui_ext_editor)
endif()
