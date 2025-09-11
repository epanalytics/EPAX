// Mocks and fakes for classes in src/Symbol.hpp

#ifndef _SYMBOL_MOCKS_HPP_
#define _SYMBOL_MOCKS_HPP_

#include <gmock/gmock.h>
#include "Section.hpp"  // Required before Symbol.hpp
#include "Symbol.hpp"

class MockSymbol : public EPAX::Symbol {
  public:
    MockSymbol(EPAX::BaseBinary* b, uint64_t o, uint64_t s, uint32_t i) 
        : Symbol(b, o, s, i) {}

    MOCK_METHOD(void, emit, (), (override));
    MOCK_METHOD(bool, isFunction, (), (override));
    MOCK_METHOD(bool, isSection, (), (override));
    MOCK_METHOD(bool, isThumbFunction, (), (override));
    
    // Allow setting name for testing - uses NameBase::setName()
    void setTestName(const std::string& name) {
        setName(name);
    }
    
    // Allow getting name for verification - uses NameBase::getName()
    std::string getTestName() const {
        return const_cast<MockSymbol*>(this)->getName();
    }
};

#endif // _SYMBOL_MOCKS_HPP_