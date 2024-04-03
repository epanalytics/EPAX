#ifndef __EPAX_Instruction_table_hpp
#define __EPAX_Instruction_table_hpp

typedef enum EPAXInstruction_e : int {
    EPAXInstruction_add = 0,
    EPAXInstruction_adrp,
    EPAXInstruction_b,
    EPAXInstruction_b_cond,
    EPAXInstruction_bl,
    EPAXInstruction_blr,
    EPAXInstruction_br,
    EPAXInstruction_cbnz,
    EPAXInstruction_cbz,
    EPAXInstruction_cmp,
    EPAXInstruction_fadd,
    EPAXInstruction_fcvtas,
    EPAXInstruction_ld1d,
    EPAXInstruction_ldr,
    EPAXInstruction_nop,
    EPAXInstruction_ret,
    EPAXInstruction_st1d,
    EPAXInstruction_st2d,
    EPAXInstruction_tbnz,
    EPAXInstruction_tbz,
    EPAXInstruction_INVALID,
    EPAXInstruction_total
} EPAXInstruction;

typedef enum EPAXDataType_e : int {
    EPAXDataType_int = 0,
    EPAXDataType_fp,
    EPAXDataType_predicate,
    EPAXDataType_polynomial,
    EPAXDataType_INVALID
} EPAXDataType;


// Is the instruction predicated?
typedef enum EPAX_PredicatedInstruction_e : int {
    EPAX_PredicatedInstruction_never = 0,
    EPAX_PredicatedInstruction_maybe,
    EPAX_PredicatedInstruction_always
} EPAX_PredicatedInstruction;



typedef struct InstructionClassification_s {
    EPAXInstruction mnemonic;
    // Data Type
    bool isConversion;
    EPAXDataType endingType;
    // -- For conversion only
    EPAXDataType startingType;

    // Insn Category
    // -- ALU
    bool isALU;
    bool isCompare; // Often ALU; Loop analysis
    // -- Branching -- Note: can only be one branch type
    bool isConditionalJump;
    bool isUnconditionalJump;
    bool isCall;
    bool isReturn;
    // -- Memory
    bool isLoad;
    bool isStore;
    // -- Other
    bool isNop;

    // Element size in bits
    signed int memoryElementSize; // msize for SVE memops, -1 if N/A

    // Number Of Elements
    EPAX_PredicatedInstruction canBePredicated;
    signed int predicateOperandIndex; // 0-index; -1 if N/A
    // For Memory operations -- 0 if doesn't load/store
    unsigned int numOperandsLoadedTo;  // e.g., LDP -- 2
    unsigned int numOperandsStoredFrom;  // e.g., STP -- 2

} InstructionClassification;


namespace EPAX {
    extern InstructionClassification InstructionClassificationTable[
      EPAXInstruction_total];
};

#endif // __EPAX_Instruction_table_hpp
