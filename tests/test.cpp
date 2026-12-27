#include <gtest/gtest.h>
#include <filesystem>
#include <unistd.h>

#include "network/config.hpp"

TEST(ConfigLoader, FindsInstalledConfigRelativeToExecutable)
{
  char path[] = "/tmp/iot-network-broker-config-XXXXXX";
  const int fd = mkstemp(path);
  ASSERT_GE(fd, 0);
  ASSERT_EQ(close(fd), 0);

  const auto executableDir = std::filesystem::read_symlink("/proc/self/exe").parent_path();
  const auto relativePath = std::filesystem::relative(path, executableDir);
  EXPECT_TRUE(std::filesystem::equivalent(iot::core::ConfigLoader::findConfigFile(relativePath), path));
  EXPECT_EQ(unlink(path), 0);
}

TEST(ConfigLoader, FallsBackToWorkingDirectory)
{
  EXPECT_EQ(iot::core::ConfigLoader::findConfigFile("/nonexistent/iot-network-broker/config.ini"), "config.ini");
}

int main(int argc, char **argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}