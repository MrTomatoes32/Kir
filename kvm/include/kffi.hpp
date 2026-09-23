class KFFI {
public:
    KFFI();
    ~KFFI();

    void invoke(
        const FunctionInfo& function,
        ffi_type* returnType,
        const std::vector<ffi_type*>& argumentTypes,
        void** arguments,
        void* result
    );

private:
    std::unordered_map<std::string, void*> libraries;

    void* getLibrary(const std::string& path);
    void* getSymbol(
        const std::string& libraryPath,
        const std::string& functionName
    );
};