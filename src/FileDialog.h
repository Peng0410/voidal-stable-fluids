#pragma once
#include <string>

// Native "open file" dialog so the user can pick a photo to turn into the
// particle silhouette.
namespace FileDialog {

// Shows a native open-file panel filtered to common image formats.
// Returns the selected path, or an empty string if the user cancelled.
std::string openImageDialog();

}
