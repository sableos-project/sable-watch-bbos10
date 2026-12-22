// The BB10 GCC 9.3 toolchain build leaves istream::ignore(streamsize) unresolved
// in libsable_engine.so, so define both specializations here.
// Do not delegate to ignore(n, eof): libstdc++ forwards that back to ignore(n).
#include <istream>
#include <limits>

namespace std {

#define SABLE_DEFINE_IGNORE(CharT)                                                   \
  template <>                                                                        \
  basic_istream<CharT>& basic_istream<CharT>::ignore(streamsize n) {                 \
    const streamsize most = numeric_limits<streamsize>::max();                       \
    _M_gcount = 0;                                                                   \
    sentry ok(*this, true);                                                          \
    if (ok) {                                                                        \
      while (n == most || _M_gcount < n) {                                           \
        if (traits_type::eq_int_type(this->rdbuf()->sbumpc(), traits_type::eof())) { \
          this->setstate(ios_base::eofbit);                                          \
          break;                                                                     \
        }                                                                            \
        if (_M_gcount < most) ++_M_gcount;                                           \
      }                                                                              \
    }                                                                                \
    return *this;                                                                    \
  }

SABLE_DEFINE_IGNORE(char)
SABLE_DEFINE_IGNORE(wchar_t)

#undef SABLE_DEFINE_IGNORE

}  // namespace std
