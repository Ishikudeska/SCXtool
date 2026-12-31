#pragma once

#include "engine/Error.h"
#include "engine/io/FileSystem.h"
#include "engine/io/RandomAccessFile.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

// Many named byte strings in one file, so a cache of tens of thousands of small files costs one file
// to write, read and delete. Layout: the magic, each entry's bytes, an index of
// (offset u64, size u64, name length u32, name), then a footer of (index offset u64, entry count u64,
// magic). Integers are little-endian.
namespace engine::pack {

class PackWriter
{
public:
    // Writes to path.part; finish() renames it over path.
    static Result<PackWriter> create(const std::filesystem::path &path);

    // Not thread-safe.
    Result<void> add(std::string_view name, std::span<const std::uint8_t> data);
    Result<void> add(std::string_view name, std::string_view text)
    {
        return add(name, std::span(reinterpret_cast<const std::uint8_t *>(text.data()), text.size()));
    }

    Result<void> finish();

    std::size_t count() const { return entries_.size(); }

private:
    struct Entry
    {
        std::uint64_t offset = 0;
        std::uint64_t size = 0;
        std::string name;
    };

    io::OutputFile file_;
    std::vector<Entry> entries_;
    std::uint64_t offset_ = 0;
};

class Pack
{
public:
    static Result<std::shared_ptr<const Pack>> open(const std::filesystem::path &path);

    std::size_t count() const { return entries_.size(); }
    std::string_view name(std::size_t index) const;
    std::uint64_t size(std::size_t index) const { return entries_[index].size; }
    std::optional<std::size_t> find(std::string_view name) const;

    // Thread-safe.
    Result<std::string> read(std::size_t index) const;

private:
    struct Entry
    {
        std::uint64_t offset = 0;
        std::uint64_t size = 0;
        std::uint32_t nameOffset = 0;
        std::uint32_t nameLength = 0;
    };

    io::RandomAccessFile file_;
    std::vector<Entry> entries_;
    std::string names_;
    std::unordered_map<std::string_view, std::uint32_t> byName_;
};

}
