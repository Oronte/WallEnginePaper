// Point d'entree des tests ctest (cible WallEnginePaperTests).
#include <cstdio>

#include "TestUtil.h"

void RunSpectrumAnalyzerTests();
void RunBeatDetectorTests();
void RunConfigTests();
void RunControlTests();
void RunEffectsTests();
void RunShaderSourceTests();
void RunPackageTests();
void RunI18nTests();
void RunDepthMapTests();

int main() {
    RunSpectrumAnalyzerTests();
    RunBeatDetectorTests();
    RunConfigTests();
    RunControlTests();
    RunEffectsTests();
    RunShaderSourceTests();
    RunPackageTests();
    RunI18nTests();
    RunDepthMapTests();
    std::printf("\n%s (%d echec(s))\n", lwe::test::g_failures == 0 ? "TOUS LES TESTS PASSENT" : "DES TESTS ECHOUENT",
                lwe::test::g_failures);
    return lwe::test::g_failures == 0 ? 0 : 1;
}
