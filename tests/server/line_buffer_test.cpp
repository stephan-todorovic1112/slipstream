#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <unistd.h>
#include <optional>
#include <string>
#include <vector>

#include "slipstream/server/line_buffer.hpp"

namespace {

    struct ChunkResultPair {
        std::string chunk;
        std::vector<Slipstream::Server::NextCommandResult> expected_results;
    };

    struct LineBufferTestData {
        std::string test_name;
        std::vector<ChunkResultPair> lines_to_write;
    };

    // Base class creates a pipe where fds[1] is the write_end
    // and fds[0] is the read_end, we give the write_end of the pipe to line_buffer
    // for testing
    class LineBufferReadTest : public testing::Test {
    protected:
        int fds[2] = {-1, -1};
        std::optional<Slipstream::Server::LineBuffer> line_buffer;

        void SetUp() override {
            ASSERT_EQ(pipe(fds), 0);

            line_buffer.emplace(fds[0]);
        }

        void TearDown() override {

            line_buffer.reset();

            if (fds[0] != -1) {
                close(fds[0]);
            }

            if (fds[1] != -1) {
                close(fds[1]);
            }
        }
    };

    class LineBufferTest
        : public LineBufferReadTest,
          public ::testing::WithParamInterface<LineBufferTestData> {
    };

}

TEST_P(LineBufferTest, LineBuffer) {
    using namespace Slipstream::Server;

    auto& buffer = line_buffer.value();

    const auto& data = GetParam();

    for (const auto& line : data.lines_to_write) {
        std::size_t expected = line.chunk.length();
        ASSERT_EQ(write(fds[1], line.chunk.c_str(), expected), expected);
        auto read_result = buffer.Read();
        ASSERT_TRUE(read_result.has_value());

        std::vector<NextCommandResult> results{};
        while (true) {

            auto next_command_result = buffer.NextCommand();

            // value is null (optional) expected->has_value() is true and value().has_value() is false
            if (next_command_result.has_value() && !next_command_result.value().has_value()) {
                break;
            }

            results.push_back(next_command_result);
        }
        EXPECT_THAT(results, testing::ElementsAreArray(line.expected_results));
    }

}

INSTANTIATE_TEST_SUITE_P(LineBufferCorrect, LineBufferTest, testing::Values(
LineBufferTestData{
    .test_name = "One_Command",
    .lines_to_write ={
        ChunkResultPair {
            .chunk = "HALT\n",
            .expected_results = {Slipstream::Messages::SessionState::Halt},
        }
    }
},
LineBufferTestData{
    .test_name = "Two_Commands_One_Write",
    .lines_to_write ={
        ChunkResultPair {
            .chunk = "HALT\nOPEN\n",
            .expected_results = {
                Slipstream::Messages::SessionState::Halt,
                Slipstream::Messages::SessionState::Open
            },
        }
    }
},
LineBufferTestData{
    .test_name = "One_Command_Two_Writes",
    .lines_to_write ={
        ChunkResultPair {
            .chunk = "HA",
            .expected_results = {},
        },
        ChunkResultPair {
            .chunk = "LT\n",
            .expected_results = {
                Slipstream::Messages::SessionState::Halt,
            },
        }
    }
},
LineBufferTestData{
    .test_name = "One_Command_With_Carriage_Return",
    .lines_to_write ={
        ChunkResultPair {
            .chunk = "HALT\r\n",
            .expected_results = {
                Slipstream::Messages::SessionState::Halt,
            },
        }
    }
},
LineBufferTestData{
    .test_name = "Empty_Line",
    .lines_to_write ={
        ChunkResultPair {
            .chunk = "\n",
            .expected_results = {
                std::unexpected{Slipstream::Server::LineParseError::UnknownCommand},
            },
        }
    }
},
LineBufferTestData{
    .test_name = "One_Unknown_One_Valid",
    .lines_to_write ={
        ChunkResultPair {
            .chunk = "UNKNOWN\n",
            .expected_results = {
            std::unexpected{Slipstream::Server::LineParseError::UnknownCommand},
            },
        },
        ChunkResultPair {
            .chunk = "HALT\n",
            .expected_results = {
                Slipstream::Messages::SessionState::Halt,
            },
        }
    }
},
LineBufferTestData{
    .test_name = "Line_Too_Long_Then_Valid",
    .lines_to_write ={
        ChunkResultPair {
            .chunk = std::string(1024, 'X'),
            .expected_results = {
            std::unexpected{Slipstream::Server::LineParseError::LineTooLong},
            },
        },
        ChunkResultPair {
            .chunk = "OPEN\n",
            .expected_results = {
                Slipstream::Messages::SessionState::Open,
            },
        }
    }
},
LineBufferTestData{
    .test_name = "Leftover_After_Partial_Line",
    .lines_to_write ={
        ChunkResultPair {
            .chunk = "HALT\nOP",
            .expected_results = {
                Slipstream::Messages::SessionState::Halt,
            },
        },
        ChunkResultPair {
            .chunk = "EN\n",
            .expected_results = {
                Slipstream::Messages::SessionState::Open,
            },
        }
    }
},
LineBufferTestData{
    .test_name = "Off_By_One",
    .lines_to_write ={
        ChunkResultPair {
            .chunk = std::string(1023, 'X') + '\n',
            .expected_results = {
                std::unexpected{Slipstream::Server::LineParseError::UnknownCommand},
            },
        }
    }
}
),
[](const testing::TestParamInfo<LineBufferTestData>& test_info) {
        return test_info.param.test_name;
    }
);

// End Of File
TEST_F(LineBufferReadTest, EndOfFile) {
    ASSERT_EQ(close(fds[1]),0);

    fds[1] = -1;

    auto result = line_buffer->Read();
    ASSERT_TRUE(!result.has_value());

    EXPECT_EQ(result.error(), Slipstream::Server::LineParseError::EndOfFile);
}

// Read Error
TEST_F(LineBufferReadTest, ReadFailed) {
    ASSERT_EQ(close(fds[0]),0);

    fds[0] = -1;

    auto result = line_buffer->Read();
    ASSERT_TRUE(!result.has_value());

    EXPECT_EQ(result.error(), Slipstream::Server::LineParseError::ReadFailed);
}

