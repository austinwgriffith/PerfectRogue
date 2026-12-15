file(READ "${INPUT}" png HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${png}")
file(WRITE "${OUTPUT}" "${bytes}\n")
