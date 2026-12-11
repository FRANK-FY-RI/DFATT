#pragma once

#include "dfa.hpp"

// Extracts the raw transition table and accepting states from the generated Flex tables.
DFA extract_raw_dfa(OptLevel opt);