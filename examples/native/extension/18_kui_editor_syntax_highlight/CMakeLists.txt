add_executable(native_extension_18_kui_editor_syntax_highlight main.cpp)
target_link_libraries(native_extension_18_kui_editor_syntax_highlight PRIVATE kui)
kui_example_page(native_extension_18_kui_editor_syntax_highlight)

# 可执行文件旁要有 kui_ext_editor（页面里的 <kui-editor> 是它提供的元素）；单独构建时没有这个目标，就由使用方自己放。
if(TARGET kui_ext_editor)
    add_dependencies(native_extension_18_kui_editor_syntax_highlight kui_ext_editor)
endif()
