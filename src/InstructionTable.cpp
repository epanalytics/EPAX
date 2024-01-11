#include "InstructionTable.hpp"

namespace EPAX {

    InstructionClassification InstructionClassificationTable[
      EPAXInstruction_total] = {
        {EPAXInstruction_abs, true},
        {EPAXInstruction_adc, true},
        {EPAXInstruction_add, true},
        {EPAXInstruction_INVALID, false}
    };

} // namespace EPAX
