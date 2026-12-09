#include "run/save.h"

#include <filesystem>   // exists, rename
#include <fstream>      // std::ofstream
#include <ios>          // std::ios::binary, std::ios::trunc
#include <set>          // ProfileProgress::entered_stages
#include <string>

#include "cJSON.h"              // cJSON_CreateObject, cJSON_PrintUnformatted, cJSON_free
#include "data/json_loader.h"   // DataError, JsonNode, with_json_file
ProfileProgress load_profile(const std::string& path) {
    ProfileProgress progress;
    if (!std::filesystem::exists(path)) return progress;   // first launch

    with_json_file(path, [&](const JsonNode& n) {
        n.require_only({"entered_stages"});
        for (const JsonNode& s : n.get_array("entered_stages"))
            progress.entered_stages.insert(s.as_string());
    });
    return progress;
}

void save_profile(const ProfileProgress& progress, const std::string& path) {
    cJSON* root = cJSON_CreateObject();
    cJSON* list = cJSON_AddArrayToObject(root, "entered_stages");
    for (const std::string& id : progress.entered_stages)
        cJSON_AddItemToArray(list, cJSON_CreateString(id.c_str()));

    char* text = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!text) throw DataError(path + ": could not build profile text");

    const std::string tmp = path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) { cJSON_free(text); throw DataError(tmp + ": cannot open for writing"); }
        out << text;
    }
    cJSON_free(text);

    std::filesystem::rename(tmp, path);   // replaces the old profile in one step
}