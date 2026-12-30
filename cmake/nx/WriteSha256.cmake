# cmake -DFILE=<path> -P WriteSha256.cmake
# Prints the SHA-256 of FILE and stores it next to it in the format that sha256sum -c reads

file(SHA256 "${FILE}" HASH)
get_filename_component(NAME "${FILE}" NAME)
file(WRITE "${FILE}.sha256" "${HASH}  ${NAME}\n")
message("SHA-256 ${NAME}: ${HASH}")
