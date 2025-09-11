// Mocks and fakes for classes in src/Section.hpp

#ifndef _SECTION_MOCKS_HPP_
#define _SECTION_MOCKS_HPP_

// Mock class for Section (abstract class)
// Used for testing other classes that interact with Section objects
class MockSection : public EPAX::Section {
public:
    MockSection(EPAX::BaseBinary* b, uint64_t fo, uint64_t fs, 
                uint64_t ma, uint64_t ms, uint32_t i, std::string n)
        : Section(b, fo, fs, ma, ms, i, n) {}
    
    MOCK_METHOD(void, emit, (), (override));
    
    // Optional overrides for type queries (can be overridden in derived mocks)
    MOCK_METHOD(bool, isBSS, (), (override));
    MOCK_METHOD(bool, isData, (), (override));
    MOCK_METHOD(bool, isDebug, (), (override));
    MOCK_METHOD(bool, isRelocation, (), (override));
    MOCK_METHOD(bool, isString, (), (override));
    MOCK_METHOD(bool, isSymbol, (), (override));
    MOCK_METHOD(bool, isText, (), (override));
    MOCK_METHOD(void, print, (std::ostream&), (override));
};

// Mock with overridden type query for testing inheritance
class MockTextSection : public MockSection {
public:
    using MockSection::MockSection;
    bool isText() override { return true; }
    void print(std::ostream& stream) override { stream << "MockTextSection"; }
};

#endif // _SECTION_MOCKS_HPP_