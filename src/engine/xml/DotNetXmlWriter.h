#pragma once

#include "engine/xml/XmlTree.h"

#include <optional>
#include <string>
#include <string_view>

namespace engine::xml {

// Writes the element as .NET's XmlDocument would: two-space indents and CRLF line breaks, or none of
// that when indent is false.
void writeDotNet(const XmlTree &tree, XmlTree::NodeId root, std::string &out, bool indent = true);

std::optional<std::string> dotNetNameError(std::string_view latin1);

void appendLatin1AsUtf8(std::string &out, std::string_view latin1);

}
