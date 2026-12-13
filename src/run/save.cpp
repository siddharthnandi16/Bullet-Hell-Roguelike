#include "run/save.h"

#include <filesystem>
#include <fstream>
#include <ios>
#include <system_error>

#include "data/json_loader.h"   // DataError

void write_text_atomic(const std::string& path, const std::string& text) {
    namespace fs = std::filesystem;
    const std::string tmp = path + ".tmp";

    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) throw DataError(tmp + ": cannot open for writing");

        out << text;
        out.close();   // flushes; a failed flush sets failbit

        if (!out) {
            std::error_code remove_ec;
            fs::remove(tmp, remove_ec);
            throw DataError(tmp + ": write failed");
        }
    }

    std::error_code rename_ec;
    fs::rename(tmp, path, rename_ec);   // replaces the old file in one step
    if (rename_ec) {
        std::error_code remove_ec;
        fs::remove(tmp, remove_ec);
        throw DataError(path + ": could not replace file: " + rename_ec.message());
    }
}
