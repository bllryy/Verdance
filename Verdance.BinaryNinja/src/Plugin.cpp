//
// Verdance.BinaryNinja plugin entry point.
//

#include <binaryninjaapi.h>

#include "Architecture.hpp"
#include "View.hpp"

BN_DECLARE_CORE_ABI_VERSION

extern "C" {
BINARYNINJAPLUGIN void CorePluginDependencies() {}

BINARYNINJAPLUGIN bool CorePluginInit() {
    verdance::bn::RegisterArchitecture();
    verdance::bn::RegisterView();
    return true;
}
}
