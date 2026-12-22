// Kod startowy rejestruje tablice zwijania stosu dla wyjątków C++, a firmware jest budowany bez wyjątków
// (exception=disabled). Puste wersje tych funkcji nie dołączają ok. 10 KB biblioteki zwijania stosu.
extern "C" {
void __register_frame_info(const void*, void*) {}
void* __deregister_frame_info(const void*) { return nullptr; }
}
