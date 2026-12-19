#pragma once
#include "Models.h"
namespace campus {
// QR version 1-L, alphanumeric, mask 0; credential fits in 25 characters.
std::vector<std::vector<int>> qrMatrix(const Text& credential);
Text qrDataURI(const Text& credential);
}
