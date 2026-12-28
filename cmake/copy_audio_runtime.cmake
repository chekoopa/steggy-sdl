get_filename_component(audio_directory "${AUDIO_DLL}" DIRECTORY)
get_filename_component(xmp_directory "${XMP_DLL}" DIRECTORY)
if(CMAKE_GET_RUNTIME_DEPENDENCIES_COMMAND MATCHES "objdump")
    set(CMAKE_GET_RUNTIME_DEPENDENCIES_TOOL objdump)
    set(CMAKE_GET_RUNTIME_DEPENDENCIES_PLATFORM "windows+pe")
endif()
file(GET_RUNTIME_DEPENDENCIES LIBRARIES "${AUDIO_DLL}" "${XMP_DLL}" DIRECTORIES "${audio_directory}" "${xmp_directory}"
    RESOLVED_DEPENDENCIES_VAR audio_dependencies UNRESOLVED_DEPENDENCIES_VAR missing
    PRE_EXCLUDE_REGEXES "api-ms-.*" "ext-ms-.*"
    POST_EXCLUDE_REGEXES ".*[Ww][Ii][Nn][Dd][Oo][Ww][Ss][/\\\\].*")
if(missing)
    message(FATAL_ERROR "Missing audio runtime dependencies: ${missing}")
endif()
# The executable deploys its compiler's MinGW runtime separately. Do not
# alternate that DLL with a different SDK copy on each incremental build.
list(FILTER audio_dependencies EXCLUDE REGEX "[/\\\\](libgcc_s_seh-1|libstdc..-6|libwinpthread-1)[.]dll$")
file(COPY "${AUDIO_DLL}" "${XMP_DLL}" ${audio_dependencies} DESTINATION "${OUTPUT_DIR}")
# Keep the installed dependency license directories with the Windows build.
get_filename_component(audio_prefix "${audio_directory}" DIRECTORY)
foreach(package SDL2_mixer libxmp libvorbis libogg flac mpg123 opusfile opus wavpack)
    if(EXISTS "${audio_prefix}/share/licenses/${package}")
        file(COPY "${audio_prefix}/share/licenses/${package}" DESTINATION "${OUTPUT_DIR}/audio-licenses")
    endif()
endforeach()
# Some SDK packages omit their license directory; retain verified upstream
# notices in-tree rather than depending on that packaging detail.
file(COPY "${CMAKE_CURRENT_LIST_DIR}/../third_party/audio/" DESTINATION "${OUTPUT_DIR}/audio-licenses/upstream")
