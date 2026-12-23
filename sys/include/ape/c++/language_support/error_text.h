/*
 * error_text.h -- the message that logic_error and runtime_error keep.
 *
 * Its own copy, because the argument may be gone before what() is called.
 * Copying an exception must not throw: when there is no memory the message
 * is lost and what() answers the class's fixed text.
 *
 * Not from the Paragon library.
 */
#ifndef APEXP_ERROR_TEXT_H
#define APEXP_ERROR_TEXT_H

#include <stdlib.h>
#include <string.h>

namespace std {

class error_text {
public:
  error_text() noexcept : m_text(nullptr) {}
  explicit error_text(char const *s) noexcept : m_text(dup(s)) {}
  error_text(error_text const &o) noexcept : m_text(dup(o.m_text)) {}
  error_text(error_text &&o) noexcept : m_text(o.m_text) { o.m_text = nullptr; }
  ~error_text() noexcept { ::free(m_text); }
  error_text &operator=(error_text const &o) noexcept {
    if (this != &o) {
      ::free(m_text);
      m_text = dup(o.m_text);
    }
    return *this;
  }
  error_text &operator=(error_text &&o) noexcept {
    char *t = m_text;
    m_text = o.m_text;
    o.m_text = t;
    return *this;
  }
  char const *get(char const *fixed) const noexcept { return m_text ? m_text : fixed; }

private:
  static char *dup(char const *s) noexcept {
    if (!s) {
      return nullptr;
    }
    decltype(sizeof(0)) const n = ::strlen(s) + 1;
    char *p = static_cast<char *>(::malloc(n));
    if (p) {
      ::memcpy(p, s, n);
    }
    return p;
  }
  char *m_text;
};

} // namespace std

#endif // APEXP_ERROR_TEXT_H
