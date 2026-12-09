add_executable(clipclean-cli main.cpp)
target_link_libraries(clipclean-cli PRIVATE clipclean::core clipclean::juce_formats)
clipclean_set_warnings(clipclean-cli ON)
