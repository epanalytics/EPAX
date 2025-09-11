// Mocks and fakes for classes in src/ElfBinary.hpp

#ifndef _ELF_BINARY_MOCKS_HPP_
#define _ELF_BINARY_MOCKS_HPP_

#include <gmock/gmock.h>
#include "Section.hpp"  // Required before Symbol.hpp
#include "Symbol.hpp"
#include "ElfBinary.hpp"

// Mock for testing ElfSymbol base class functionality
class MockElfSymbol : public EPAX::Elf::ElfSymbol {
  public:
    MockElfSymbol(EPAX::BaseBinary* b, uint64_t o, uint64_t s, uint32_t i)
        : ElfSymbol(b, o, s, i) {}
    
    // Pure virtual methods from ElfSymbol that must be implemented
    MOCK_METHOD(uint64_t, getNameIndex, (), (override));
    MOCK_METHOD(uint64_t, getValue, (), (override));
    MOCK_METHOD(uint32_t, getSection, (), (override));
    MOCK_METHOD(uint64_t, getSize, (), (override));
    MOCK_METHOD(uint32_t, getType, (), (override));
    MOCK_METHOD(uint32_t, getBinding, (), (override));
    MOCK_METHOD(uint64_t, getVisibility, (), (override));
    
    MOCK_METHOD(void, setNameIndex, (uint64_t), (override));
    MOCK_METHOD(void, setValue, (uint64_t), (override));
    MOCK_METHOD(void, setSection, (uint32_t), (override));
    MOCK_METHOD(void, setSize, (uint64_t), (override));
    MOCK_METHOD(void, setType, (uint32_t), (override));
    MOCK_METHOD(void, setBinding, (uint32_t), (override));
    MOCK_METHOD(void, setVisibility, (uint64_t), (override));
    
    // Helper methods for testing
    void setTestName(const std::string& name) {
        setName(name);
    }
    
    void setTestGnuHash(uint32_t bucket, uint32_t hash) {
        setBucket(bucket);
        setHash(hash);
    }
};

// Mock for SectionHeader (needed for inSection() tests)
class MockSectionHeader : public EPAX::Elf::SectionHeader {
  public:
    MockSectionHeader(EPAX::BaseBinary* b, uint64_t o, uint64_t s, uint32_t i)
        : SectionHeader(b, o, s, i) {}
    
    // Override virtual methods from base class
    MOCK_METHOD(void, emit, (), (override));
    MOCK_METHOD(void, print, (std::ostream&), (override));
    
    // Override pure virtual methods from base class  
    MOCK_METHOD(uint64_t, getNameIndex, (), (override));
    MOCK_METHOD(uint64_t, getType, (), (override));
    MOCK_METHOD(uint64_t, getFlags, (), (override));
    MOCK_METHOD(uint64_t, getVirtAddr, (), (override));
    MOCK_METHOD(uint64_t, getFOffset, (), (override));
    MOCK_METHOD(uint64_t, getSize, (), (override));
    MOCK_METHOD(uint64_t, getSectionLink, (), (override));
    MOCK_METHOD(uint64_t, getAlignment, (), (override));
    MOCK_METHOD(uint64_t, getEntrySize, (), (override));
    
    MOCK_METHOD(void, setType, (uint64_t), (override));
    MOCK_METHOD(void, setVirtAddr, (uint64_t), (override));
    MOCK_METHOD(void, setFOffset, (uint64_t), (override));
    MOCK_METHOD(void, setAlignment, (uint64_t), (override));
    MOCK_METHOD(void, setSize, (uint64_t), (override));
};

#endif // _ELF_BINARY_MOCKS_HPP_
