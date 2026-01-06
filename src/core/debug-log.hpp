#pragma once

#include <fstream>
#include <string>
#include <chrono>
#include <mutex>

/**
 * File-based debug logger for tracking down freezes.
 * Writes to ~/.config/hypr/plugins/hypr-coat/debug.log
 */
class DebugLog {
 public:
  static DebugLog& get() {
    static DebugLog instance;
    return instance;
  }

  void log(const std::string& msg) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_file.is_open()) {
      m_file.open(m_path, std::ios::app);
    }
    if (m_file.is_open()) {
      auto now = std::chrono::system_clock::now();
      auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()).count();
      m_file << "[" << ms << "] " << msg << std::endl;
      m_file.flush();
    }
  }

  void startSession() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_file.open(m_path, std::ios::trunc);  // Clear old logs
    if (m_file.is_open()) {
      m_file << "=== HYPR-COAT DEBUG SESSION START ===" << std::endl;
      m_file.flush();
    }
  }

  void close() {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_file.is_open()) {
      m_file << "=== SESSION END ===" << std::endl;
      m_file.close();
    }
  }

 private:
  DebugLog() = default;
  ~DebugLog() { close(); }

  std::ofstream m_file;
  std::mutex m_mutex;
  std::string m_path = "/home/snawy/.config/hypr/plugins/hypr-coat/debug.log";
};

#define DLOG(msg) DebugLog::get().log(msg)
