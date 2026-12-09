#include "stage_select.h"

// Reads the profile. A missing file means a new profile, which is empty.
// A file that exists but can't be read throws DataError.
ProfileProgress load_profile(const std::string& path);

// Writes the profile atomically: to a temporary file, then renamed into place.
void save_profile(const ProfileProgress& progress, const std::string& path);