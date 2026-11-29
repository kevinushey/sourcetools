#ifndef SOURCETOOLS_READ_POSIX_MEMORY_MAPPED_CONNECTION_H
#define SOURCETOOLS_READ_POSIX_MEMORY_MAPPED_CONNECTION_H

#include <cstdlib>
#include <fcntl.h>
#include <sys/mman.h>

#include <sourcetools/platform/platform.h>

namespace sourcetools {
namespace detail {

class MemoryMappedConnection
{
public:

  MemoryMappedConnection(int fd, index_type size)
    : size_(size)
  {
#ifdef MAP_POPULATE
    map_ = (char*) ::mmap(0, size, PROT_READ, MAP_SHARED | MAP_POPULATE, fd, 0);
#else
    map_ = (char*) ::mmap(0, size, PROT_READ, MAP_SHARED, fd, 0);
#endif

#if defined(POSIX_MADV_SEQUENTIAL) && defined(POSIX_MADV_WILLNEED)
    // advice values are an enumeration, not bit flags, so each one
    // needs its own call
    ::posix_madvise((void*) map_, size, POSIX_MADV_SEQUENTIAL);
    ::posix_madvise((void*) map_, size, POSIX_MADV_WILLNEED);
#endif
  }

  ~MemoryMappedConnection()
  {
    if (map_ != MAP_FAILED)
      ::munmap(map_, size_);
  }

  bool open()
  {
    return map_ != MAP_FAILED;
  }

  operator char*() const
  {
    return map_;
  }

private:
  char* map_;
  index_type size_;
};

} // namespace detail
} // namespace sourcetools

#endif /* SOURCETOOLS_READ_POSIX_MEMORY_MAPPED_CONNECTION_H */
