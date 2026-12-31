#include "engine/pack/Pack.h"

#include "engine/Try.h"

#include <cstring>

namespace engine::pack {

namespace {

constexpr char kMagic[8] = {'S', 'C', 'X', 'P', 'A', 'C', 'K', '1'};
constexpr std::size_t kFooterSize = 8 + 8 + sizeof kMagic;
constexpr std::size_t kEntryHeaderSize = 8 + 8 + 4;

void put64(std::string &out, std::uint64_t v)
{
    for (int i = 0; i < 8; ++i)
        out.push_back(static_cast<char>((v >> (8 * i)) & 0xFF));
}

void put32(std::string &out, std::uint32_t v)
{
    for (int i = 0; i < 4; ++i)
        out.push_back(static_cast<char>((v >> (8 * i)) & 0xFF));
}

std::uint64_t get64(const std::uint8_t *p)
{
    std::uint64_t v = 0;
    for (int i = 7; i >= 0; --i)
        v = (v << 8) | p[i];
    return v;
}

std::uint32_t get32(const std::uint8_t *p)
{
    return std::uint32_t(p[0]) | (std::uint32_t(p[1]) << 8) | (std::uint32_t(p[2]) << 16) |
           (std::uint32_t(p[3]) << 24);
}

std::span<const std::uint8_t> bytesOf(const std::string &s)
{
    return std::span(reinterpret_cast<const std::uint8_t *>(s.data()), s.size());
}

}

Result<PackWriter> PackWriter::create(const std::filesystem::path &path)
{
    auto file = io::OutputFile::create(path, true);
    if (!file)
        return std::unexpected(file.error());
    PackWriter writer;
    writer.file_ = std::move(*file);
    SC_TRY(writer.file_.write(std::span(reinterpret_cast<const std::uint8_t *>(kMagic), sizeof kMagic)));
    writer.offset_ = sizeof kMagic;
    return writer;
}

Result<void> PackWriter::add(std::string_view name, std::span<const std::uint8_t> data)
{
    if (name.size() > 0xFFFFFFFFu)
        return fail(Errc::Unsupported, "pack entry name is too long");
    SC_TRY(file_.write(data));
    entries_.push_back({offset_, data.size(), std::string(name)});
    offset_ += data.size();
    return {};
}

Result<void> PackWriter::finish()
{
    std::string index;
    for (const Entry &e : entries_) {
        put64(index, e.offset);
        put64(index, e.size);
        put32(index, static_cast<std::uint32_t>(e.name.size()));
        index += e.name;
    }
    put64(index, offset_);
    put64(index, entries_.size());
    index.append(kMagic, sizeof kMagic);
    SC_TRY(file_.write(bytesOf(index)));
    return file_.commit();
}

Result<std::shared_ptr<const Pack>> Pack::open(const std::filesystem::path &path)
{
    auto file = io::RandomAccessFile::open(path);
    if (!file)
        return std::unexpected(file.error());
    const std::uint64_t fileSize = file->size();
    const std::string where = path.string();
    if (fileSize < sizeof kMagic + kFooterSize)
        return fail(Errc::Format, where + " is not a pack (too small)");

    std::uint8_t footer[kFooterSize];
    SC_TRY(file->readAt(fileSize - kFooterSize, footer));
    if (std::memcmp(footer + 16, kMagic, sizeof kMagic) != 0)
        return fail(Errc::Format, where + " is not a pack");
    const std::uint64_t indexOffset = get64(footer);
    const std::uint64_t count = get64(footer + 8);
    const std::uint64_t indexEnd = fileSize - kFooterSize;
    if (indexOffset < sizeof kMagic || indexOffset > indexEnd ||
        count > (indexEnd - indexOffset) / kEntryHeaderSize)
        return fail(Errc::Corrupt, where + ": bad pack index");

    std::vector<std::uint8_t> index(static_cast<std::size_t>(indexEnd - indexOffset));
    SC_TRY(file->readAt(indexOffset, index));

    std::shared_ptr<Pack> pack(new Pack());
    pack->entries_.reserve(static_cast<std::size_t>(count));
    std::size_t pos = 0;
    for (std::uint64_t i = 0; i < count; ++i) {
        if (index.size() - pos < kEntryHeaderSize)
            return fail(Errc::Corrupt, where + ": pack index is truncated");
        Entry e;
        e.offset = get64(&index[pos]);
        e.size = get64(&index[pos + 8]);
        e.nameLength = get32(&index[pos + 16]);
        pos += kEntryHeaderSize;
        if (index.size() - pos < e.nameLength || e.offset > indexOffset || e.size > indexOffset - e.offset)
            return fail(Errc::Corrupt, where + ": bad pack entry " + std::to_string(i));
        e.nameOffset = static_cast<std::uint32_t>(pack->names_.size());
        pack->names_.append(reinterpret_cast<const char *>(&index[pos]), e.nameLength);
        pos += e.nameLength;
        pack->entries_.push_back(e);
    }
    pack->byName_.reserve(pack->entries_.size());
    for (std::size_t i = 0; i < pack->entries_.size(); ++i)
        pack->byName_.insert_or_assign(pack->name(i), static_cast<std::uint32_t>(i));
    pack->file_ = std::move(*file);
    return std::shared_ptr<const Pack>(std::move(pack));
}

std::string_view Pack::name(std::size_t index) const
{
    const Entry &e = entries_[index];
    return std::string_view(names_.data() + e.nameOffset, e.nameLength);
}

std::optional<std::size_t> Pack::find(std::string_view name) const
{
    if (const auto it = byName_.find(name); it != byName_.end())
        return it->second;
    return std::nullopt;
}

Result<std::string> Pack::read(std::size_t index) const
{
    const Entry &e = entries_[index];
    std::string out(static_cast<std::size_t>(e.size), '\0');
    SC_TRY(file_.readAt(e.offset, std::span(reinterpret_cast<std::uint8_t *>(out.data()), out.size())));
    return out;
}

}
