#include <gtest/gtest.h>

#include <filesystem>

#include "htwos/platform/process_registry.hpp"

TEST(ProcessRegistry, loadsJsonManifests)
{
    const auto repo_root = std::filesystem::path(__FILE__).parent_path()
                               .parent_path()
                               .parent_path()
                               .parent_path();
    const auto processes_dir = repo_root / "processes";
    if (!std::filesystem::is_directory(processes_dir)) {
        GTEST_SKIP() << "processes dir missing";
    }
    htwos::platform::ProcessRegistry registry(processes_dir);
    const auto manifests = registry.listManifests();
    EXPECT_GE(manifests.size(), 9u);
    EXPECT_TRUE(registry.findById("P01").has_value());
}