juce_add_gui_app(ClipClean
    PRODUCT_NAME "ClipClean"
    COMPANY_NAME "ClipClean")

target_sources(ClipClean PRIVATE
    Main.cpp
    MainComponent.cpp)

target_compile_definitions(ClipClean PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:ClipClean,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:ClipClean,JUCE_VERSION>")

target_link_libraries(ClipClean
    PRIVATE
        clipclean::core
        juce::juce_audio_utils
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
