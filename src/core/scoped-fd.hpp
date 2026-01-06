#pragma once

#include <unistd.h>

/**
 * RAII wrapper for file descriptors.
 * Automatically closes on destruction.
 */
class ScopedFd {
 public:
  ScopedFd() = default;
  explicit ScopedFd(int fd) : m_fd(fd) {}
  
  ~ScopedFd() {
    if (m_fd >= 0) {
      close(m_fd);
    }
  }

  // No copy
  ScopedFd(const ScopedFd&) = delete;
  ScopedFd& operator=(const ScopedFd&) = delete;

  // Move OK
  ScopedFd(ScopedFd&& other) noexcept : m_fd(other.m_fd) {
    other.m_fd = -1;
  }
  ScopedFd& operator=(ScopedFd&& other) noexcept {
    if (this != &other) {
      if (m_fd >= 0) close(m_fd);
      m_fd = other.m_fd;
      other.m_fd = -1;
    }
    return *this;
  }

  int get() const { return m_fd; }
  bool valid() const { return m_fd >= 0; }
  
  int release() {
    int fd = m_fd;
    m_fd = -1;
    return fd;
  }

  void reset(int fd = -1) {
    if (m_fd >= 0) close(m_fd);
    m_fd = fd;
  }

 private:
  int m_fd = -1;
};
