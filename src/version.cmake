# Resolve BUILD_COMMIT_ID for src/version.h.in (@VERSION@).
# Prefer a short hash from `git describe --tags --long --match vX.Y.Z`. --tags
# is required because release tags such as v3.3.6 are lightweight, and plain
# `git describe --match` ignores unannotated tags. --long is required because
# an exact tag otherwise prints only the tag name, with no -g<hash>. If
# describe fails or the regex yields nothing, fall back to rev-parse so the
# version string never ends up as "3.2.0.13[]".

execute_process(
  COMMAND "${GIT}" describe --tags --long --dirty --match "v${VERSION}"
  RESULT_VARIABLE RET
  OUTPUT_VARIABLE DESCRIPTION
  OUTPUT_STRIP_TRAILING_WHITESPACE
  ERROR_QUIET
)

set(_commit "")
if(NOT RET)
  # git describe emits the abbreviated object name after "-g".
  string(REGEX MATCH "-g([0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f])[0-9a-f]*(-dirty)?$" STUB_VAR "${DESCRIPTION}")
  set(_commit "${CMAKE_MATCH_1}${CMAKE_MATCH_2}")
endif()

if(_commit STREQUAL "")
  if(RET)
    message(WARNING "Cannot determine current revision via git describe (match v${VERSION}). Falling back to rev-parse.")
  else()
    message(WARNING "git describe produced no commit id ('${DESCRIPTION}'). Falling back to rev-parse.")
  endif()
  execute_process(
    COMMAND "${GIT}" rev-parse --short=7 HEAD
    RESULT_VARIABLE REV_RET
    OUTPUT_VARIABLE _commit
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
  )
  if(REV_RET OR _commit STREQUAL "")
    if(DEFINED COMMIT AND NOT COMMIT STREQUAL "")
      set(_commit "${COMMIT}")
    else()
      set(_commit "unknown")
    endif()
  endif()
endif()

set(VERSION "${_commit}")
configure_file("src/version.h.in" "${TO}")
