/**
 * @file DarmInstruction.cpp
 *
 * @section LICENSE
 * This file is part of the EPAX toolkit.
 * 
 * Copyright (c) 2013, EP Analytics, Inc.
 * All rights reserved.
 * 
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#ifdef HAVE_DARM

#include "EPAXCommonInternal.hpp"
#include "BaseClass.hpp"

#include "DarmInstruction.hpp"
#include "Hash.hpp"
#include "Function.hpp"

extern "C" {
#include "darm.h"
};

namespace EPAX {

    void Instruction::disassemble(rawbyte_t* buf, uint64_t addr, const uint32_t size, std::vector<Instruction*>& insns, std::map<uint64_t, uint32_t>& insn_map, DisasmMode mode, Function* func, std::vector<void*>& handlers, bool isARMv8){

        EPAXAssert(!isARMv8, "Cannot handle ARMv8 with darm disassembler");

        uint64_t iaddr = 0;
        for (uint32_t cur = 0; cur < size; ){
            iaddr = addr + cur;

            // machinations to make sure we don't go out of bounds on buf
            uint32_t len = 4;
            if (DisasmMode_ARM == mode){
                len = 4;
            } else if (DisasmMode_THUMB == mode){
                len = 2;
            } else if (DisasmMode_THUMB2 == mode){
                if (IS_THUMB2_32BIT(buf[cur] | buf[cur+1])){
                    len = 4;
                } else {
                    len = 2;
                }
            }

            if (DisasmMode_THUMB == mode){
                len = 2;
            } else if (DisasmMode_THUMB2 == mode){
                if (cur + 2 > size) break;
                if (IS_THUMB2_32BIT((buf[cur] << 8) | (buf[cur+1] << 0))){
                    len = 2;
                }
            }

            if (cur + len > size) break;

            Instruction* insn = new DarmInstruction(iaddr, &(buf[cur]), func, mode);
            cur += insn->getMemorySize();

            insn_map[addr] = insns.size();
            insns.push_back(insn);
        }
    }

    void Instruction::freedisasm(std::vector<void*>& handlers){
        EPAXAssert(handlers.size() == 0, "Incorrect number of handlers for "
          "this disassembler");
    }

#define DARM_REGLIST_HASREG(__list, __reg) ((__list >> __reg) != 0)
#define DARM_PREDICATE_UNCOND(__pred) (C_AL == __pred)

    PredCondition DarmToPredCondition(darm_cond_t ec){
        PredCondition cond;

#define __cond_case(__cond, __cond) case C_ ## __cond : cond = PredCondition_ ## __cond; break
        switch (ec){
            __cond_case(EQ);
            __cond_case(NE);
            __cond_case(HS);
            __cond_case(LO);
            __cond_case(MI);
            __cond_case(PL);
            __cond_case(VS);
            __cond_case(VC);
            __cond_case(HI);
            __cond_case(LS);
            __cond_case(GE);
            __cond_case(LT);
            __cond_case(GT);
            __cond_case(LE);
            __cond_case(AL);
            __cond_case(UNCOND);
            case C_INVLD: cond = PredCondition_INVALID; break;
            default:
                EPAXDie("Unexpected condition given to conversion method");
        };
        return cond;
    }

    darm_mode_t DisasmToDarmMode(DisasmMode mode){
        darm_mode_t dm;
#define __mode_case(__mode) case DisasmMode_ ## __mode : dm = M_ ## __mode; break
        switch (mode){
            __mode_case(ARM);
            __mode_case(THUMB);
            __mode_case(THUMB2_16);
            __mode_case(THUMB2);
            __mode_case(ARM_VFP);
            __mode_case(THUMB2_VFP);
            __mode_case(ARM_NEON);
            __mode_case(THUMB2_NEON);
            __mode_case(INVLD);
            default:
                EPAXDie("Unexpected mode being converted");
        };
        return dm;
    }
 
    // TODO: assumes a 32-bit normal ARM instrution for now
    DarmInstruction::DarmInstruction(const uint64_t a, const rawbyte_t* r, Function* func, const DisasmMode mode)
        : Instruction(a, r, func)
    {
        uint32_t insn;
        uint16_t insn1, insn2;

        info = (darm_t*)malloc(sizeof(darm_t));

        // TODO: assumes little endian
        bzero(info, sizeof(darm_t));

        switch(mode){

        case M_ARM:
            insn = (r[0] << 0) | (r[1] << 8) | (r[2] << 16) | (r[3] << 24);
            disasm_res = darm_armv7_disasm(info, insn);
            if(disasm_res != 0) {
                EPAXErr << "Unable to disassemble   ARM: " << insn << "\n";
            }
            break;

        case M_THUMB2:
            insn1 = (r[0] << 0) | (r[1] << 8);
            insn2 = 0;
            if (IS_THUMB2_32BIT(insn1)){
                insn2 = (r[2] << 0) | (r[3] << 8);
            }
            disasm_res = darm_thumb2_disasm(info, insn1, insn2);
            if(disasm_res != 0 && insn2 != 0) {
                EPAXErr << "Unable to disassemble THU32: " << insn1 << ", " << insn2 << "\n";
            }

            // TODO: this is a hack because darm messes up some of these
            if (!info->size){
                info->size = 2;
                if (IS_THUMB2_32BIT(insn1)){
                    info->size = 4;
                }
            }

        if(disasm_res == 0 || insn2 != 0) {
                break;
            }

        case M_THUMB:
            insn1 = (r[0] << 0) | (r[1] << 8);
            disasm_res = darm_thumb_disasm(info, insn1);
            if(disasm_res != 0) {
                EPAXErr << "Unable to disassemble THUMB: " << insn1 << "\n";
            }

            // TODO info size should be set by darm
            if(!info->size) {
                info->size = 2;
            }

            break;


        default:
            EPAXErr << "Unexpected mode given to Instruction constructor";
        }

        EPAXAssert(2 == info->size || 4 == info->size, "Unexpected instruction "
          "size: " << DEC(info->size));
        setMemorySize(info->size);
    }

    DarmInstruction::~DarmInstruction(){
        if (info) free(info);
        if (original) {
            delete original;
        }
        Instruction::~Instruction();
    }

    void DarmInstruction::replaceInstruction(rawbyte_t* insnBuf, const uint32_t size) {
        ShouldNotArrive;
    }

    std::string DarmInstruction::stringRep(){
        darm_str_t s;
        if (!disasm_res && darm_str2(info, &s, 1) == 0){
            return std::string(s.instr);
        }
        return std::string(NAME_UNKNOWN);
    }

    PredCondition DarmInstruction::getCondition(){
        return DarmToPredCondition(info->cond);
    }

    void DarmInstruction::print(std::ostream& stream){
        darm_str_t s;
        uint32_t blen = info->size * 2;

        if (!disasm_res){
            darm_str2(info, &s, 1);
            stream << (isBranch()? (hasFallthrough()? "BrF": "Br"):"") << TAB << HEX(getMemoryAddress()) << ":" << TAB << std::setfill('0') << std::setw(blen) << std::hex << info->w << TAB << s.instr;
        } else {
            stream << TAB << HEX(getMemoryAddress()) << ":" << TAB << std::setfill('0') << std::setw(blen) << std::hex << info->w << TAB << NAME_UNKNOWN;
        }

        std::vector<uint64_t> targets;
        getControlTargets(targets);
        EPAXAssert(targets.size() > 0, "Every instruction should have at least "
          "one control flow target");

        uint64_t ft = hasFallthrough()? fallthroughTarget() : INVALID_ADDRESS;

        bool first = true;
        for (uint32_t i = 0; i < targets.size(); i++){
            if (targets[i] != ft){
                if (first){
                    first = false;
                    stream << TAB;
                }
                if (targets[i] == INVALID_ADDRESS){
                    stream << NAME_UNKNOWN;
                } else {
                    stream << HEX(targets[i]);
                    if (IS_VALID_PTR(function)){
                        if (function->inRange(targets[i])){
                            stream << "<" << function->getName() << "+" << HEX(targets[i] - function->getMemoryAddress()) << ">";
                        } else {
                            Function* tgt = function->getBinary()->findFunction(targets[i]);
                            if (IS_VALID_PTR(tgt)){
                                stream << "<" << tgt->getName() << "+" << HEX(targets[i] - tgt->getMemoryAddress()) << ">";
                            } else {
                                stream << "<" << NAME_UNKNOWN << ">";
                            }
                        }
                    }
                }
                if (i < targets.size() - 1){
                    stream << ",";
                }
            }
        }
        stream << ENDL;
        /*
        EPAXOut << TAB << "DEST" << TAB << HEX(info->destreg1) << TAB << HEX(info->destreg2) << ENDL;
        EPAXOut << TAB << "SRC" << TAB << HEX(info->opreg1) << TAB << HEX(info->opreg2) << TAB << HEX(info->opreg3) << ENDL;
        EPAXOut << TAB << "LIST" << TAB << HEX(info->regslist) << ENDL;
        */
    }

    bool DarmInstruction::generatesPCRelativeOffset() {
        ShouldNotArrive;
    }
    bool DarmInstruction::isConditionalBranch(){
        if (touchesPC() && (!DARM_PREDICATE_UNCOND(info->cond) || I_CBZ == info->instr || I_CBNZ == info->instr)){
            return true;
        }
        return false;
    }

    bool DarmInstruction::touchesPC(){
        if (I_B    == info->instr || 
            I_BL   == info->instr || 
            I_BX   == info->instr || 
            I_BLX  == info->instr || 
            I_BXJ  == info->instr ||
            I_CBZ  == info->instr ||
            I_CBNZ == info->instr ||
            PC  == info->Rd || 
            PC  == info->Rd ||
            DARM_REGLIST_HASREG(info->reglist, PC)){
            return true;
        }
        return false;
    }

    bool DarmInstruction::isUnconditionalBranch(){
        if (touchesPC() && DARM_PREDICATE_UNCOND(info->cond)){
            return true;
        }
        return false;
    }

    bool DarmInstruction::isCall(){
        if (I_BL  == info->instr ||
            I_BLX == info->instr){
            return true;
        }
        return false;
    }

    uint64_t DarmInstruction::getBranchTarget(){
        EPAXAssert(isBranch(), "Cannot call this on a non-branch");
        if (info->I == B_INVLD){
            return INVALID_ADDRESS;
        }

        uint64_t baddr = getMemoryAddress();

        // if THUMB -> ARM, PC is 4-aligned before adding br offset
        if (M_THUMB2 == info->mode && I_BLX == info->instr){
            baddr = ALIGN_PWR2(baddr, 2);
        }

        // 16-bit modes
        if (M_THUMB == info->mode || M_THUMB2_16 == info->mode || M_THUMB2 == info->mode){
            baddr += 4;
        }
        // 32-bit modes
        else if (M_ARM == info->mode){
            baddr += 8;
        }
        else {
            EPAXAssert(false, "Unexpected info->mode found: " 
              << DEC(info->mode));
        }
        return (0xffffffff & (baddr + info->imm));
    }

    bool DarmInstruction::hasFallthrough(){
        if (!isBranch()){
            return true;
        }
        if (isConditionalBranch()){
            return true;
        }
        if (isCall()){
            return true;
        }
        return false;
    }

    uint64_t DarmInstruction::fallthroughTarget(){
        EPAXAssert(hasFallthrough(), "Cannot call this on an instruction w/o "
          "fallthrough");
        return getMemoryAddress() + getMemorySize();
    }

    uint32_t DarmInstruction::getControlTargets(std::vector<uint64_t>& tgts){
        if (hasFallthrough()){
            tgts.push_back(fallthroughTarget());
        }
        if (isBranch()){
            tgts.push_back(getBranchTarget());
        }
        EPAXAssert(tgts.size() > 0, "This instruction appears to have no "
          "control targets");
        return tgts.size();
    }

    bool DarmInstruction::isFpOp(){
        switch(info->dtype) {
            case D_F64:
            case D_F32:
            case D_F16:
                return true;
            default:
                break; // fallthrough
        }
        switch(info->stype) {
            case D_F64:
            case D_F32:
            case D_F16:
                return true;
            default:
                break; // fallthrough
        }
        return false;
    }

    bool DarmInstruction::isLoad(){
        switch(info->instr) {
            case I_LDR:
            case I_VLD1:
            case I_VLD2:
            case I_VLD3:
            case I_VLD4:
            case I_VLDR:
            case I_VLDM:
            case I_VLDMIA:
            case I_VLDMDB:
            case I_POP:
            case I_VPOP:
                return true;
            default:
                return false;
        }
    }

    bool DarmInstruction::isStore(){
        switch(info->instr){
            case I_STR:
            case I_VST1:
            case I_VST2:
            case I_VST3:
            case I_VST4:
            case I_VSTR:
            case I_VSTM:
            case I_VSTMIA:
            case I_VSTMDB:
            case I_PUSH:
            case I_VPUSH:
                return true;
            default:
                return false;
        }
    }
  
    bool DarmInstruction::isNop() {
        ShouldNotArrive;
    }
    
    uint32_t DarmInstruction::getSourceRegisterSizeInBits(){
        darm_reg_t rn = info->Rn;

        if(rn >= r0 && rn <= r15) {
            return 32;
        } else if(rn >= s0 && rn <= s31) {
            return 32;
        } else if(rn >= d0 && rn <= d31) {
            return 64;
        } else if(rn >= q0 && rn <= q15) {
            return 128;
        } else {
            return 0;
        }
    }

    uint32_t DarmInstruction::getSourceDatatypeSizeInBits(){
        switch(info->stype) {
            case D_F64:
            case D_I64:
            case D_64:
            case D_S64:
            case D_U64:
            return 64;
            case D_F32:
            case D_S32:
            case D_U32:
            case D_I32:
            case D_32:
                return 32;
            case D_F16:
            case D_S16:
            case D_U16:
            case D_I16:
            case D_16:
                return 16;
            case D_8:
            case D_I8:
            case D_S8:
            case D_U8:
                return 8;
            case D_INVLD:
                return 0;

            // no default to encourage compiler warnings on missing values
        }
        ShouldNotArrive;
    }

    bool DarmInstruction::isADRPInsn() {
        ShouldNotArrive;
    }

    uint32_t DarmInstruction::getBytes(std::vector<uint8_t>& bytes) {
      ShouldNotArrive;
    }

    uint64_t DarmInstruction::getNumBytes() {
      ShouldNotArrive;
    }

    Instruction* DarmInstruction::createInstrumentedInstruction(Function* newFunction) {
      ShouldNotArrive;
    }

} // namespace EPAX

#endif // HAVE_DARM
