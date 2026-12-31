#pragma once

#include <QString>

// Deleting a cache of tens of thousands of files takes Windows seconds. These move it out of the way
// at once and delete it on a background thread. A delete cut short when the app quits is finished by
// sweepDiscarded the next time.
namespace core::discard {

// An unused sibling path for path, named <name>.discard-<n>.
QString aside(const QString &path);

// Deletes path on a background thread.
void inBackground(const QString &path);

// Renames path aside and deletes it on a background thread. False if path could not be renamed, so
// nothing is deleted; true if it is gone from path, or was never there.
bool moveAsideAndDelete(const QString &path);

// Deletes, on a background thread, anything left aside for path.
void sweep(const QString &path);

}
