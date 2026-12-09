# Applied globally, before any dependency is added, so that everything in the
# process is instrumented. Mixing instrumented and plain code gives false
# positives with container overflow checks.
if(CLIPCLEAN_SANITIZE)
    if(MSVC)
        message(FATAL_ERROR "CLIPCLEAN_SANITIZE is only supported with GCC or Clang")
    endif()
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
    add_link_options(-fsanitize=address,undefined)
endif()
