#include <iostream>
#include <fstream>
#include <filesystem>
#include <thread>
#include <mutex>
#include <vector>
#include <map>
#include <set>
#include <chrono>
#include <cstdlib>
#include <sstream>
#include <regex>
#include <chrono>

int totalFiles = 0;
int compiledFiles = 0;
int skippedFiles = 0;

namespace fs = std::filesystem;
std::mutex cout_mutex;

// Cache of file timestamps
std::map<std::string, fs::file_time_type> buildCache;

// Map of cpp file -> headers it includes
std::map<std::string, std::set<std::string>> dependencies;

// Load timestamp cache
void loadCache(const std::string &cacheFile)
{
    std::ifstream infile(cacheFile);
    if (!infile)
        return;
    std::string file;
    std::time_t rawtime;
    while (infile >> file >> rawtime)
    {
        buildCache[file] = fs::file_time_type(std::chrono::seconds(rawtime));
    }
}

// Save timestamp cache
void saveCache(const std::string &cacheFile)
{
    std::ofstream outfile(cacheFile);
    for (const auto &[file, ftime] : buildCache)
    {
        auto sctp = std::chrono::time_point_cast<std::chrono::seconds>(ftime);
        auto secs = sctp.time_since_epoch().count();
        outfile << file << " " << secs << "\n";
    }
}

// Extract #include "..." dependencies from a .cpp file
std::set<std::string> extractHeaders(const std::string &file)
{
    std::set<std::string> headers;
    std::ifstream in(file);
    std::string line;
    std::regex include_regex(R"(#include\s+\"([^\"]+)\")");
    std::smatch match;
    while (std::getline(in, line))
    {
        if (std::regex_search(line, match, include_regex))
        {
            headers.insert(match[1].str());
        }
    }
    return headers;
}

// Determine if file is modified (source or any header it includes)
bool isModified(const std::string &cppPath, const std::string &includeDir)
{
    auto cppTime = fs::last_write_time(cppPath);
    auto cppSecs = std::chrono::time_point_cast<std::chrono::seconds>(cppTime);

    if (buildCache.find(cppPath) == buildCache.end() ||
        cppSecs != std::chrono::time_point_cast<std::chrono::seconds>(buildCache[cppPath]))
        return true;

    for (const auto &header : dependencies[cppPath])
    {
        std::string headerPath = includeDir + "/" + header;
        if (fs::exists(headerPath))
        {
            auto hdrTime = fs::last_write_time(headerPath);
            auto hdrSecs = std::chrono::time_point_cast<std::chrono::seconds>(hdrTime);

            if (buildCache.find(headerPath) == buildCache.end() ||
                hdrSecs != std::chrono::time_point_cast<std::chrono::seconds>(buildCache[headerPath]))
                return true;
        }
    }

    return false;
}

// Compile one file
void compileFile(const std::string &file, const std::string &buildDir, const std::string &includeDir)
{
    std::string filename = fs::path(file).filename().string();
    std::string output = buildDir + "/" + filename.substr(0, filename.find_last_of(".")) + ".o";
    std::string cmd = "g++ -std=c++17 -I" + includeDir + " -c " + file + " -o " + output;

    int result = system(cmd.c_str());
    std::lock_guard<std::mutex> lock(cout_mutex);
    if (result == 0)
    {
        std::cout << "[Compiled] " << file << "\n";
        buildCache[file] = fs::last_write_time(file);
        for (const auto &header : dependencies[file])
        {
            std::string headerPath = includeDir + "/" + header;
            if (fs::exists(headerPath))
            {
                buildCache[headerPath] = fs::last_write_time(headerPath);
            }
        }
    }
    else
    {
        std::cerr << "[Failed] " << file << "\n";
    }
}

int main()
{
    std::string srcDir = "src";
    std::string includeDir = "include";
    std::string buildDir = "build";
    std::string cacheFile = ".buildcache";

    loadCache(cacheFile);
    if (!fs::exists(buildDir))
        fs::create_directory(buildDir);

    std::vector<std::string> cppFiles;
    for (const auto &entry : fs::recursive_directory_iterator(srcDir))
    {
        if (entry.path().extension() == ".cpp")
        {
            std::string cppPath = entry.path().string();
            dependencies[cppPath] = extractHeaders(cppPath);
            cppFiles.push_back(cppPath);
        }
    }

    std::vector<std::thread> threads;

    auto buildStart = std::chrono::high_resolution_clock::now();
    auto compileStart = std::chrono::high_resolution_clock::now();

    for (const auto &cpp : cppFiles)
    {
        if (isModified(cpp, includeDir))
        {
            compiledFiles++;
            threads.emplace_back(compileFile, cpp, buildDir, includeDir);
            // compileFile(cpp,buildDir,includeDir);
        }
        else
        {
            skippedFiles++;
            std::cout << "[Skipped] " << cpp << "\n";
        }
    }

    for (auto &t : threads)
        t.join();

    auto compileEnd = std::chrono::high_resolution_clock::now();
    auto linkStart = std::chrono::high_resolution_clock::now();

    // Parallel link step (simulated with single step here for simplicity)
    std::cout << "[Linking]...\n";
    std::string linkCmd = "g++ build/*.o -o app";
    int linkStatus = system(linkCmd.c_str());
    if (linkStatus == 0)
        std::cout << "[Linked] -> ./app\n";
    else
        std::cerr << "[Link Failed]\n";

    auto linkEnd = std::chrono::high_resolution_clock::now();
    auto buildEnd = std::chrono::high_resolution_clock::now();

    saveCache(cacheFile);
    std::cout << "✅ Build completed.\n";

    // ⏱️ Time Calculation
    auto buildDuration = std::chrono::duration_cast<std::chrono::milliseconds>(buildEnd - buildStart);
    auto compileDuration = std::chrono::duration_cast<std::chrono::milliseconds>(compileEnd - compileStart);
    auto linkDuration = std::chrono::duration_cast<std::chrono::milliseconds>(linkEnd - linkStart);

    // 📊 Print Report
    std::cout << "\n=== 🧾 Build Summary ===\n";
    std::cout << "Files Scanned:    " << (compiledFiles + skippedFiles) << '\n';
    std::cout << "Files Compiled:   " << compiledFiles << '\n';
    std::cout << "Files Skipped:    " << skippedFiles << '\n';
    std::cout << "Compile Time:     " << compileDuration.count() << " ms\n";
    std::cout << "Link Time:        " << linkDuration.count() << " ms\n";
    std::cout << "Total Build Time: " << buildDuration.count() << " ms\n";

    return 0;
}
