// A valid DLL intentionally lacking the Markdown parser exports.
extern "C" __declspec(dllexport) int __cdecl unrelatedFunction() noexcept
{
    return 0;
}
