#pragma once
#include "../../shared/batch.hpp"

// Member 2 only. Helpers beyond the shared contract.
namespace cartap {
bool batch_valid(const Batch &in);      // every record encodes
bool seed_practice(const Batch &in);    // practice build, desk only
}
