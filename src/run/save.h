#pragma once

#include <string>

// Writes text to path atomically: to path + ".tmp", then renamed over path.
// Throws DataError if the write or the rename fails. On failure the file at path is left unchanged.
void write_text_atomic(const std::string& path, const std::string& text);
