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

// Do operands use the GPRs (W, X)?
typedef enum EPAX_UseGPRegister_e : int {
    EPAX_UseGPRegister_never = 0,
    EPAX_UseGPRegister_maybe,
    EPAX_UseGPRegister_always
} EPAX_UseGPRegister;

// Do operands use the SIMD&FP floating-point registers (H, S, D)?
typedef enum EPAX_UseFPRegister_e : int {
    EPAX_UseFPRegister_never = 0,
    EPAX_UseFPRegister_maybe,
    EPAX_UseFPRegister_always
} EPAX_UseFPRegister;

// Do operands use the SIMD&FP vector registers (V)?
typedef enum EPAX_UseSIMDRegister_e : int {
    EPAX_UseSIMDRegister_never = 0,
    EPAX_UseSIMDRegister_maybe,
    EPAX_UseSIMDRegister_always
} EPAX_UseSIMDRegister;

// Do operands use the SVE vector registers (Z)?
typedef enum EPAX_UseSVERegister_e : int {
    EPAX_UseSVERegister_never = 0,
    EPAX_UseSVERegister_maybe,
    EPAX_UseSVERegister_always
} EPAX_UseSVERegister;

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
    EPAXDataType startingType;
    // -- For conversion only
    EPAXDataType endingType;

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
    // Note: destination is where result is written. For most insns,
    // this is the first operand(s). For stores, this is memory operand(s)
    // For insns like INCW, where the destination register is also a source
    bool destinationIsASource;
    EPAX_UseGPRegister destinationCanBeGPR;
    EPAX_UseFPRegister destinationCanBeFPRegister;
    EPAX_UseSIMDRegister destinationCanBeSIMDRegister;
    EPAX_UseSVERegister destinationCanBeSVERegister;
    EPAX_UseGPRegister sourceCanBeGPR;
    EPAX_UseFPRegister sourceCanBeFPRegister;
    EPAX_UseSIMDRegister sourceCanBeSIMDRegister;
    EPAX_UseSVERegister sourceCanBeSVERegister;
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
