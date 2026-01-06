#pragma once

#include <string>
#include <functional>
#include <thread>
#include <atomic>
#include <cstdio>
#include <array>

/**
 * Safe subprocess execution with timeout.
 * Runs commands without blocking the main thread.
 */
class CommandRunner {
 public:
  struct Result {
    bool success = false;
    std::string output;
    int exitCode = -1;
  };

  /**
   * Run command synchronously with timeout.
   * Uses `timeout` command to prevent hanging.
   * @param cmd Command to run
   * @param timeoutSec Timeout in seconds
   * @return Result with output and exit code
   */
  static Result run(const std::string& cmd, int timeoutSec = 2) {
    Result result;
    
    // Wrap with timeout command
    std::string wrappedCmd = "timeout " + std::to_string(timeoutSec) + 
                             " " + cmd + " 2>/dev/null";
    
    FILE* pipe = popen(wrappedCmd.c_str(), "r");
    if (!pipe) {
      result.exitCode = -1;
      return result;
    }

    std::array<char, 256> buffer;
    while (fgets(buffer.data(), buffer.size(), pipe) != nullptr) {
      result.output += buffer.data();
    }

    int status = pclose(pipe);
    result.exitCode = WEXITSTATUS(status);
    result.success = (result.exitCode == 0);
    
    return result;
  }

  /**
   * Run command asynchronously.
   * Callback is invoked from a detached thread - caller must handle
   * thread safety for any shared state updates.
   * @param cmd Command to run
   * @param callback Called with result (from background thread!)
   * @param timeoutSec Timeout in seconds
   */
  static void runAsync(const std::string& cmd,
                       std::function<void(Result)> callback,
                       int timeoutSec = 2) {
    // Detached thread - fire and forget
    std::thread([cmd, callback, timeoutSec]() {
      Result result = run(cmd, timeoutSec);
      if (callback) {
        callback(result);
      }
    }).detach();
  }
};
