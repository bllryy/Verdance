# cpptrace and libassert stop with #error on FreeBSD. Their Linux code only needs ELF and POSIX
# interfaces that FreeBSD also has, and copes with a missing /proc, so select it there.
# HEADER is the file holding the platform check. Safe to run more than once.
if (NOT DEFINED HEADER)
    message(FATAL_ERROR "HEADER is required")
endif ()

file(READ "${HEADER}" content)
if (NOT content MATCHES "__FreeBSD__")
    set(check "#elif defined(__linux)\n")
    string(FIND "${content}" "${check}" position)
    if (position EQUAL -1)
        message(FATAL_ERROR "Could not find the platform check in ${HEADER}")
    endif ()
    string(REPLACE "${check}" "#elif defined(__linux) || defined(__FreeBSD__)\n" content "${content}")
    file(WRITE "${HEADER}" "${content}")
endif ()
