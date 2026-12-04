#pragma once
#include <poker/Card.hpp>
#include <vector>

namespace poker {

// 5, 6 или 7 карт. Чем меньше результат, тем сильнее рука.
int evaluate(const std::vector<Card>& cards);

}  // namespace poker