# Classification Notes #

A place for documenting decisions and ambiguity in the classification table.

## ADD ##

There are *many* versions of the ADD instruction. For the most part, there are 
three named registers, all the same type. Determining the datatype for these 
is easy and normal. There is one SVE version of the instruction, ADD 
(immediate), which adds an immediate to each element in an SVE register and 
places the result in an SVE register. How this actually happens architecturally 
is not documented. I believe it is okay to label this as `vint` (as 
opposed to something more complicated like `int>vint>vint`). 

## ADDHN, ADDHN2 ##

I have labeled these as "conversions", since the number of elements and element 
size will change between the input and result.

## AUT* ##

The Authentication instructions all call undocumented authentication 
routines. For now, it is better to not assume anything about which 
architectural components are hit. Calling it special.

## BFCVTN ##

The SIMD and SVE versions of this instruction are actually quite different, 
which could be problematic. The SIMD version converts 4 32-bit elements into 
4 16-bit elements. The SVE version converts *two* full 32-bit vectors (with 
VL/32 elements each) and converts them into one vector with VL/16 16-bit 
elements.

## BGRP ##

BGRP groups bits for each element. It's not clear if this would use the ALU or
not, but it probably does.

## BLRA* ##

The Branch with Link to Register + pointer authentication instructions call 
undocumented authentication routines. Calling them special.

## BRA* ##

The Branch to Register + pointer authentication instructions call 
undocumented authentication routines. Calling them special.

## BRB ##

Special instruction since we don't know how it is executed.

## BRK ##

Considering this special since we don't have a good "type" for instructions 
that generate exceptions.

## BTI ##

Considering this special because it is mostly used for generating exceptions, 
and we don't have a good data type for that.

## CLAST* ##

These instructions extract a single element. Even if it is extracted from a 
vector, only one element is moved/operated on. So the adjusted number of 
elements is 1.

## CLRBHB ##

There is not enough documentation to know how to describe this instruction so 
calling it special.

## CLREX ##

There is not enough documentation to know how to describe this instruction so 
calling it special.

## COMPACT ##

It's unclear if the "shuffling" done by this instruction uses the ALU. So we 
will just assume it doesn't for now

## COSP ##

The algorithm behind COSP is not documented in the manual so labeling it special

## CPP ##

The algorithm behind CPP is not documented in the manual so labeling it special

## CRC32* ##

These instructions have one source and one destination operand that are 32 
bits. The other source can change, but since one destination is always 32, 
we will consider this type to just be "int:32 bits"

## CSDB ##

The CSDB operation is not documented in the manual. Marking it as special.

## DCPS* ##

Changes PE State to EL1 when executed in DEBUG state. a lot of conditionals are 
applied that can change how this instruction is handled. Calling it special.

## DGH ##

An instruction that hints at something, not clear what it does from 
documentation. Calling it special.

## DMB, DSB ##

Data Memory Barrier, Data Synchronization Barrier. Instructions are not well 
documented. Calling it special.

## DRPS ##

Debug restore PE state. Instruction is not well documented. Calling it special.

## EOR ##

EOR (immediate) on the SVE registers only operates on 64-bit elements, but the 
size specifier may say differently. Unfortunately, EOR (vectors) does not have 
to be 64-bit elements so we cannot adjust the element size/number of elements. 
Not much that can be done here, so we will just go with the EOR (vectors) 
classification.

## FCADD ##

FCADD operates on complex numbers, where the real component is in one element 
and the imaginary component is in a second element. So, even though the 
description says that the number of complex numbers is half the VAS (so 4S 
would imply 2 complex numbers), each element is still operated on. Thus, we are
considering this to be as many elements as the VAS describes. So 4S means 2 
complex numbers but we're operating on 4 elements (2 real components + 2 
imaginary components)

## FCM\* -- SIMD ##

The FCM\* instructions (like FCMEQ) really set a SIMD mask. This is not 
something we can handle (nor do we really care about handling it at this point).
We have chosen to call these instructions conversion instructions (from fp to 
int) since the conversion will at least let the user know that a conversion is 
happening, even if it's not *exactly* right.

## SYS & alias AT, DC, DVP ##

There is little documentation about what happens with the SYS mnemonic and it's 
aliases. Better to not assume anything at this point. Calling it special.
