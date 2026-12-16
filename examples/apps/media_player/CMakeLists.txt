# ==============================================================================
# kui_media_player — a playlist of real audio and video files
#
# page.html and its sidecars (sample_audio.mp3 / sample_video.mp4) are deployed
# by kui_example_page(). The <audio> / <video> elements need the media plugin
# DLLs beside the executable (see the POST_BUILD copy commands below); in-tree,
# this target is also what puts them into the shared output directory that
# native/media/01..03 run from.
# ==============================================================================

add_executable(kui_media_player main.cpp)
target_link_libraries(kui_media_player PRIVATE kui)
kui_example_page(kui_media_player)

# Plugin DLLs are looked up differently in the two modes:
#   - In-tree:    the plugins are standalone CMake projects under
#                 <root>/extensions/kui_media_{audio,video}/ (the top-level
#                 CMakeLists does not add_subdirectory them), so each builds
#                 into its own build/Release (see the 'Build it first' message
#                 below). They used to live in <root>/build_{audio,video}/.
#   - Standalone: <SDK>/bin/kui_media_audio.dll + kui_media_video.dll.
if(KUI_EXAMPLES_STANDALONE)
    set(_audio_dll "${Kui_RUNTIME_DIR}/kui_media_audio.dll")
    set(_video_dll "${Kui_RUNTIME_DIR}/kui_media_video.dll")
else()
    set(_audio_dll "${KUI_EXAMPLES_ROOT_DIR}/extensions/kui_media_audio/build/Release/kui_media_audio.dll")
    set(_video_dll "${KUI_EXAMPLES_ROOT_DIR}/extensions/kui_media_video/build/Release/kui_media_video.dll")
endif()

# --- FFmpeg runtime DLLs (in-tree only) ---
# In standalone mode the FFmpeg DLLs live in <SDK>/bin/ and are deployed by
# kui_copy_runtime_dlls() at the bottom of this file (see Mode-B branch).
# In in-tree mode they are taken from beside the built kui_media_video.dll:
# the plugin's build copies exactly the FFmpeg it was linked and
# license-checked against there (plus LICENSE.FFmpeg*.txt). Re-globbing
# third_party/ffmpeg-*/ here could pick a different FFmpeg than the plugin --
# up to 3.61.7 it took the first match, a hand-placed GPL build
# (T-DEBT-SDK-WINDOWS-FFMPEG-GPL-BUILD).

# --- POST_BUILD: Copy audio + video plugin + FFmpeg DLLs ---
# Two modes:
#   - Standalone: one kui_copy_runtime_dlls() call deploys kui.dll +
#     kui_media_audio.dll + kui_media_video.dll + the 5 FFmpeg DLLs
#     (registered globally by find_package(Kui COMPONENTS MediaAudio
#     MediaVideo) in examples/CMakeLists.txt).
#   - In-tree: copy the audio plugin, video plugin, and the 5 FFmpeg
#     DLLs individually -- the plugins are built as standalone projects
#     under extensions/, and the video plugin's build puts its FFmpeg
#     beside it.
if(KUI_EXAMPLES_STANDALONE)
    kui_copy_runtime_dlls(kui_media_player)
else()
    if(EXISTS "${_audio_dll}")
        add_custom_command(TARGET kui_media_player POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${_audio_dll}" "$<TARGET_FILE_DIR:kui_media_player>/"
            COMMENT "Copying kui_media_audio.dll to output directory"
        )
    else()
        message(STATUS "kui_media_player: kui_media_audio.dll not found at ${_audio_dll}")
        message(STATUS "  Build it first: cd extensions/kui_media_audio && cmake -B build && cmake --build build --config Release")
    endif()

    if(EXISTS "${_video_dll}")
        add_custom_command(TARGET kui_media_player POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${_video_dll}" "$<TARGET_FILE_DIR:kui_media_player>/"
            COMMENT "Copying kui_media_video.dll to output directory"
        )
        # FFmpeg runtime DLLs required by kui_media_video.dll, from beside the
        # plugin (see above). Only the 5 linked stems; the version suffix is
        # globbed, so an FFmpeg major bump (avcodec-<N> -> avcodec-<N+1>) needs no
        # CMake edit. The license texts travel with them.
        get_filename_component(_video_dir "${_video_dll}" DIRECTORY)
        foreach(_libstem avcodec avformat avutil swresample swscale)
            file(GLOB _matched "${_video_dir}/${_libstem}-[0-9]*.dll")
            if(_matched)
                list(GET _matched 0 _dll_path)
                get_filename_component(_dll_name "${_dll_path}" NAME)
                add_custom_command(TARGET kui_media_player POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${_dll_path}" "$<TARGET_FILE_DIR:kui_media_player>/"
                    COMMENT "Copying FFmpeg ${_dll_name}"
                )
            else()
                message(STATUS "kui_media_player: ${_libstem}-*.dll missing beside ${_video_dll} -- "
                    "rebuild extensions/kui_media_video (its build copies the FFmpeg runtime there)")
            endif()
        endforeach()
        file(GLOB _ffmpeg_texts "${_video_dir}/LICENSE.FFmpeg*.txt")
        foreach(_text IN LISTS _ffmpeg_texts)
            add_custom_command(TARGET kui_media_player POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${_text}" "$<TARGET_FILE_DIR:kui_media_player>/"
                COMMENT "Copying FFmpeg license text"
            )
        endforeach()
    else()
        message(STATUS "kui_media_player: kui_media_video.dll not found at ${_video_dll}")
        message(STATUS "  Build it first: cd extensions/kui_media_video && cmake -B build && cmake --build build --config Release")
    endif()
endif()
