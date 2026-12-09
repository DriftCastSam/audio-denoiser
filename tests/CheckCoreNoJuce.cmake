file(GLOB_RECURSE files "${CORE_DIR}/*.hpp" "${CORE_DIR}/*.cpp" "${CORE_DIR}/*.h")

foreach(f IN LISTS files)
    file(STRINGS "${f}" hits REGEX "#[ \t]*include[ \t]*[<\"]juce_|juce::")
    if(hits)
        message(SEND_ERROR "${f} references JUCE: ${hits}")
    endif()
endforeach()
