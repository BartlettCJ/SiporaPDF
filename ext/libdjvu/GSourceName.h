#ifndef _GSOURCENAME_H_
#define _GSOURCENAME_H_

// Retain the diagnostic filename without embedding the build directory.
#if defined(__FILE_NAME__)
# define DJVU_SOURCE_NAME __FILE_NAME__
#elif defined(_MSC_VER)
constexpr int djvu_source_name_offset(const char* path)
{
  int name = 0;
  for (int i = 0; path[i]; ++i)
    if (path[i] == '/' || path[i] == '\\')
      name = i + 1;
  return name;
}

template<int N> struct DjVuSourceName
{
  char value[N] = {};
  constexpr explicit DjVuSourceName(const char* name)
  {
    for (int i = 0; i < N; ++i)
      value[i] = name[i];
  }
};

# define DJVU_SOURCE_NAME ([] { \
    constexpr int offset = djvu_source_name_offset(__FILE__); \
    static constexpr DjVuSourceName<sizeof(__FILE__) - offset> name(__FILE__ + offset); \
    return name.value; \
  }())
#else
# define DJVU_SOURCE_NAME __FILE__
#endif

#endif
