#pragma once

#include <string_view>
#include <map>

namespace mime {

// Common MIME types for ESP32 web servers
constexpr std::pair<std::string_view, std::string_view> mimeTypes[] = {
    // Web content (most common)
    {"html", "text/html"},
    {"htm", "text/html"},
    {"css", "text/css"},
    {"js", "text/javascript"},
    {"mjs", "text/javascript"},
    {"json", "application/json"},
    {"xml", "application/xml"},
    
    // Images (for UI/icons)
    {"png", "image/png"},
    {"jpg", "image/jpeg"},
    {"jpeg", "image/jpeg"},
    {"gif", "image/gif"},
    {"svg", "image/svg+xml"},
    {"ico", "image/x-icon"},
    {"webp", "image/webp"},
    
    // Fonts
    {"woff", "font/woff"},
    {"woff2", "font/woff2"},
    {"ttf", "font/ttf"},
    {"otf", "font/otf"},
    
    // Text/Config files
    {"txt", "text/plain"},
    {"csv", "text/csv"},
    {"log", "text/plain"},
    {"ini", "text/plain"},
    {"conf", "text/plain"},
    
    // Data formats
    {"bin", "application/octet-stream"},
    {"gz", "application/gzip"},
    {"zip", "application/zip"},
    
    // Firmware/Updates
    {"hex", "application/octet-stream"},
    {"elf", "application/octet-stream"},
    
    // Manifest
    {"manifest", "text/cache-manifest"},
    {"appcache", "text/cache-manifest"},
    
    // Default
    {"", "application/octet-stream"}
};

constexpr size_t mimeTypesCount = sizeof(mimeTypes) / sizeof(mimeTypes[0]);

// Helper function to get MIME type from extension
// inline const char* getMimeType(std::string_view extension) {
//     for (size_t i = 0; i < mimeTypesCount; ++i) {
//         if (mimeTypes[i].first == extension) {
//             return mimeTypes[i].second.data();
//         }
//     }
//     return "application/octet-stream"; // default
// }

// Alternative: using std::map (not constexpr in C++17, but initialized at startup)
// inline const std::map<std::string_view, std::string_view>& getMimeMap() {
const std::map<std::string_view, std::string_view> mimeMap(mimeTypes, mimeTypes + mimeTypesCount);
    // return map;
// }

// constexpr const char* getMimeFromExtension(const char* ext) {
// 	if(strcmp(ext, "html") == 0) return "text/html";
// 	if(strcmp(ext, "htm") == 0) return "text/html";
// 	if(strcmp(ext, "css") == 0) return "text/css";
// 	if(strcmp(ext, "js") == 0) return "application/javascript";
// 	if(strcmp(ext, "json") == 0) return "application/json";
// 	if(strcmp(ext, "png") == 0) return "image/png";
// 	if(strcmp(ext, "jpg") == 0) return "image/jpeg";
// 	if(strcmp(ext, "jpeg") == 0) return "image/jpeg";
// 	if(strcmp(ext, "gif") == 0) return "image/gif";
// 	if(strcmp(ext, "svg") == 0) return "image/svg+xml";
// 	if(strcmp(ext, "txt") == 0) return "text/plain";
// 	if(strcmp(ext, "pdf") == 0) return "application/pdf";
// 	// Add more as needed
// 	return "application/octet-stream";

// 	//gz, js, json, map, json5, jsonml, webmanifest, mp4, mpg4, mp4s, m4p, doc, dot, pdf
// }

} // namespace mime