Clay_String string8_to_clay_string(String8 str) {
  return (Clay_String) {.isStaticallyAllocated = false, .chars = (const char*) str.str, .length = str.size};
}
