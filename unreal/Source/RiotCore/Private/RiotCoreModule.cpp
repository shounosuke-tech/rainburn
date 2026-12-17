// RiotCore の中で Unreal に依存する唯一のファイル。単体テストのビルドでは除く (tools/dev.ps1)。
#include "Modules/ModuleManager.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, RiotCore)
