#ifndef __EPAX_Instruction_table_hpp
#define __EPAX_Instruction_table_hpp

typedef enum EPAXInstruction_e : int {
    EPAXInstruction_abs = 0,
    EPAXInstruction_adc,
    EPAXInstruction_add,
    EPAXInstruction_INVALID,
    EPAXInstruction_total
} EPAXInstruction;

typedef struct InstructionClassification_s {
    EPAXInstruction mnemonic;
    bool isALU;
} InstructionClassification;


namespace EPAX {
    extern InstructionClassification InstructionClassificationTable[
      EPAXInstruction_total];
};

#endif // __EPAX_Instruction_table_hpp
