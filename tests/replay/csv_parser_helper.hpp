#pragma once

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>

class CsvParserTest : public testing::Test {
protected:
    std::filesystem::path file_path;

    void SetUp() override {
        const auto* test_info = testing::UnitTest::GetInstance()->current_test_info();
        std::string file_name = std::string(test_info->test_suite_name()) + "_" + test_info->name() + ".csv";
        std::ranges::replace(file_name,'/', '_');
        file_path = std::filesystem::path(testing::TempDir()) / file_name;
    }

    void TearDown() override {
        std::error_code error;
        std::filesystem::remove(file_path, error);
    }

    void WriteFile(std::string_view text) const {
        std::ofstream out(file_path, std::ios::binary | std::ios::trunc);

        ASSERT_TRUE(out.is_open());

        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        ASSERT_TRUE(out.good());
    }
};
