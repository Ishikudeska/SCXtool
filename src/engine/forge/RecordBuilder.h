#pragma once

#include "engine/forge/DataForge.h"
#include "engine/xml/XmlTree.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace engine::forge {

struct BuildOptions
{
    int maxPointerDepth = 100;
    int maxReferenceDepth = 1;
    int maxNodes = 10000;
    bool nullArrayErrors = true;
    // unforge writes a struct instance in full at every pointer to it, which grows combinatorially when
    // shared instances point at each other. A record that passes this many elements is built again so
    // that, inside a repeated copy of an instance, instances already written become a stub naming them:
    // <Struct __pointer="Struct[0012]" />. 0 does that for every record; SIZE_MAX never does.
    std::size_t collapseSharedAbove = 1'000'000;
};

class RecordBuilder
{
public:
    explicit RecordBuilder(const DataForge &forge, BuildOptions options = {});

    xml::XmlTree::NodeId build(std::uint32_t index, xml::XmlTree &tree);

private:
    enum class ChildKind { None, Attribute, Element };
    struct Child
    {
        ChildKind kind = ChildKind::None;
        xml::XmlTree::NodeId element = xml::XmlTree::kNone;
    };

    using NodeId = xml::XmlTree::NodeId;

    NodeId readRecordAtIndex(std::uint32_t index);
    NodeId recordAsXml(std::uint32_t index);
    NodeId readRecordByReference(const std::uint8_t *guid);
    NodeId readStructAtIndex(NodeId node, std::uint32_t structIndex, std::uint32_t variant);
    NodeId readStructAs(NodeId node, std::uint32_t structIndex);
    template <class Consume> void structChildren(NodeId target, std::uint32_t structIndex, Consume &&consume);
    Child readValue(NodeId target, std::uint32_t property);
    void readArray(NodeId array, std::uint32_t property);
    NodeId readArrayValue(std::uint32_t property, std::uint32_t firstIndex, std::uint16_t offset);

    const std::uint8_t *take(std::size_t n);
    const std::uint8_t *poolEntry(Pool pool, std::uint32_t index) const;
    std::string_view textAt(std::uint32_t offset) const;

    NodeId newPropertyElement(std::uint32_t property);
    NodeId newStructElement(std::uint32_t structIndex);
    NodeId newLatin1Element(std::string_view latin1);
    NodeId withValue(NodeId element, std::string_view value);
    Child appendPropertyAttribute(NodeId target, std::uint32_t property, std::string_view value);

    bool followReferences() const
    {
        return options_.maxReferenceDepth > static_cast<int>(structStack_.size());
    }
    bool followStrongPointers() const
    {
        return options_.maxPointerDepth > static_cast<int>(recordStack_.size());
    }

    const DataForge &forge_;
    BuildOptions options_;
    xml::XmlTree *tree_ = nullptr;
    std::uint64_t pos_ = 0;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> structStack_;
    std::vector<std::uint32_t> recordStack_;
    std::string scratch_;
    bool collapse_ = false;
    std::unordered_map<std::uint64_t, bool> written_;
    int repeatDepth_ = 0;
};

bool writeRecordXml(RecordBuilder &builder, xml::XmlTree &tree, std::uint32_t index, std::string &out,
                    bool indent = true);

}
