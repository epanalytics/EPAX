/*
 * @COPYRIGHT
 * Copyright 2021, EP Analytics, Inc., All Rights Reserved.
 */

#ifndef __EPAX_Epax_Tool_hpp__
#define __EPAX_Epax_Tool_hpp__


// Arguments can be required, optional, or unused for a tool
typedef enum EpaxToolArgumentStatus_e : int {
    EpaxToolArgumentStatus_required = 0,
    EpaxToolArgumentStatus_optional,
    EpaxToolArgumentStatus_unused,
    EpaxToolArgumentStatus_forbidden
} EpaxToolArgumentStatus;


// A base epax tool that can do a lot of common instrumentation
// functionality (e.g. adding MPI_Init wrappers or parsing common arguments)
class EpaxTool {
  protected:
    // Required members
    std::string extension;  // Extension for instrumented files
    std::string fileName;   // The file being examined by EPAX
    std::string sveLength;  // Length of the z register in bits
    std::string toolName;   // Every tool needs a name

    // User Options
    std::string excludelistName;    // name of function excludelist file
    std::string includelistName;    // name of function includelist file
    std::vector<std::string> libsToLink; // names of a library to link to
                                         //   inst bin
    bool mainImage;               // Is this the main image (app v lib)
    bool threaded;                // Is the app threaded - default: false
    int sveLengthInt;             // Lenghth of the z register in bits, no def


    // Other members
    boost::program_options::options_description argumentDescription;
    std::map<std::string, EpaxToolArgumentStatus> argumentStatus = { 
      { "app",          EpaxToolArgumentStatus_required },
      { "excl",         EpaxToolArgumentStatus_optional },
      { "incl",         EpaxToolArgumentStatus_optional },
      { "images",       EpaxToolArgumentStatus_optional },
      { "lnc",          EpaxToolArgumentStatus_optional },
      { "threaded",     EpaxToolArgumentStatus_optional },
      { "svelen",       EpaxToolArgumentStatus_optional }};
    EPAX::BIN epaxBinary;   // Create with initializeBinary
    std::string toolExecutableName;

    // Output
    void print(std::string prefix, std::string msg, std::ostream& output);
  public:
    EpaxTool(std::string tool, std::string ext) : extension(ext), fileName(""),
      toolName(tool), excludelistName(""), includelistName(""),
      mainImage(true), threaded(false), sveLengthInt(0),
      epaxBinary(nullptr), toolExecutableName("") { }
    virtual ~EpaxTool();

    // Error checking for class members
    void checkExtensionSet();
    void checkFileExists(std::string name);
    void checkFileNameSet();
    void checkToolExecutableNameSet();

    // Getters
    EPAX::BIN getBinary() { return epaxBinary; }
    std::string getExcludelistName() { return excludelistName; }
    std::string getIncludelistName() { return includelistName; }
    std::string getExtension() { return extension; }
    std::string getFileName() { return fileName; }
    std::string getToolName() { return toolName; }
    bool hasExcludelist() { return (!excludelistName.empty()); }
    bool hasIncludelist() { return (!includelistName.empty()); }
    bool hasLibsToLink() { return (!libsToLink.empty()); }
    bool isMainImage() { return mainImage; }
    bool isThreaded() { return threaded; }
    int getSveLength() { return sveLengthInt; }

    // Setters
    void setExtension(std::string e) { extension = e; }
    void setFileName(std::string n) { fileName = n; }
    void setToolName(std::string n) { toolName = n; }
    void setMainImage(bool m) { mainImage = m; }
    void setThreaded(bool t = true) { threaded = t; }
    void setSveLength(int sveLength) { sveLengthInt = sveLength; }

    // Command-line parsing functionality
    // Inheriting classes can use this function to change default args
    virtual void modifyCommandLineDefaults() {}
    // Parse command-line arguments
    void parseArguments(int argc, char** argv);
    // Print program options
    void printUsage(std::ostream& output = std::cout);

    // Output
    void printError(std::string msg, std::ostream& output = std::cerr);
    void printInfo(std::string msg, std::ostream& output = std::cout);
    void printWarning(std::string msg, std::ostream& output = std::cout);

    // Common functionality
    // Create the instrumented binary
    void generateInstrumentedBinary();
    // Get a final function -- MPI_Finalize or _fini
    EPAX::FUNC getFiniFunction();
    // Get functions in includelist or not in excludelist
    std::set<std::string> getFunctionsToInstrument();
    // Create an EPAX Binary to be examined/instrumented -- stored in epaxBinary
    EPAX::BIN initializeBinary();
    void setUpFinalization(EPAX::VAR imageID);
    void setUpInitialization(EPAX::VAR data, EPAX::VAR imageID, EPAX::VAR
      threadData);
    // Add epa-inst-libs MPI_Init wrappers
    void wrapMPIInit();
};

// An EpaxTool that collects the address stream -- needs sve length
class AddressStreamTool : public EpaxTool {
  public:
    AddressStreamTool(std::string tool, std::string ext) : EpaxTool(tool, ext){}
    virtual ~AddressStreamTool() {}
    void modifyCommandLineDefaults();
};

#endif // __EPAX_Epax_Tool_hpp__
