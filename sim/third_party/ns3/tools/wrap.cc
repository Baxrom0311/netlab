// Link-closure probe: reports a TypeId looked up by name that is not registered (the object
// defining it was not linked), then exits 3.
#include "ns3/type-id.h"
#include <cstdio>
#include <cstdlib>
using namespace ns3;
extern "C" TypeId __real__ZN3ns36TypeId12LookupByNameENSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEE(std::string);
extern "C" TypeId __wrap__ZN3ns36TypeId12LookupByNameENSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEE(std::string name) {
    TypeId t;
    if (!TypeId::LookupByNameFailSafe(name, &t)) {
        std::fprintf(stderr, "MISSING-TYPEID %s\n", name.c_str());
        std::_Exit(3);
    }
    return t;
}
