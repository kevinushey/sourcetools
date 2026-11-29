#include <sourcetools/read/read.h>
#include <sourcetools/r/r.h>

#include <cstring>
#include <new>

#define R_NO_REMAP
#include <R.h>
#include <Rinternals.h>

namespace sourcetools {
namespace {

// The R objects returned by the readers are built straight from the mapped
// file, so the R API is called while the mapping is live. R errors longjmp
// past C++ destructors; hence the mapping is heap-allocated and released
// through R_ExecWithCleanup() (see readFile()) rather than by scope exit.
class MappedFile : noncopyable
{
public:

  explicit MappedFile(const char* path)
    : conn_(path), pMap_(NULL), size_(0)
  {
  }

  ~MappedFile()
  {
    delete pMap_;
  }

  bool open()
  {
    if (!conn_.open())
      return false;

    if (!conn_.size(&size_))
      return false;

    // an empty file cannot be mapped
    if (size_ == 0)
      return true;

    pMap_ = new (std::nothrow) detail::MemoryMappedConnection(conn_, size_);
    return pMap_ != NULL && pMap_->open();
  }

  const char* data() const
  {
    return pMap_ ? static_cast<const char*>(*pMap_) : "";
  }

  index_type size() const
  {
    return size_;
  }

private:
  detail::FileConnection conn_;
  detail::MemoryMappedConnection* pMap_;
  index_type size_;
};

SEXP createChar(const char* begin, const char* end)
{
  return Rf_mkCharLenCE(begin, end - begin, CE_UTF8);
}

SEXP createRaw(const char* begin, const char* end)
{
  SEXP rawSEXP = Rf_allocVector(RAWSXP, end - begin);
  std::memcpy(RAW(rawSEXP), begin, end - begin);
  return rawSEXP;
}

// Collects one R object per line into an R vector. The number of lines is
// not known up front, so the vector is grown by doubling and trimmed to
// size at the end.
class LineCollector : noncopyable
{
public:

  LineCollector(SEXPTYPE type, R_xlen_t capacity)
    : type_(type), size_(0), capacity_(capacity)
  {
    dataSEXP_ = Rf_allocVector(type_, capacity_);
    PROTECT_WITH_INDEX(dataSEXP_, &index_);
  }

  ~LineCollector()
  {
    UNPROTECT(1);
  }

  void operator()(const char* begin, const char* end)
  {
    if (size_ == capacity_)
      resize(capacity_ * 2);

    if (type_ == STRSXP)
      SET_STRING_ELT(dataSEXP_, size_, createChar(begin, end));
    else
      SET_VECTOR_ELT(dataSEXP_, size_, createRaw(begin, end));

    ++size_;
  }

  // The result is no longer protected once the collector is destroyed.
  SEXP finish()
  {
    if (size_ != capacity_)
      resize(size_);

    return dataSEXP_;
  }

private:

  void resize(R_xlen_t capacity)
  {
    dataSEXP_ = Rf_xlengthgets(dataSEXP_, capacity);
    REPROTECT(dataSEXP_, index_);
    capacity_ = capacity;
  }

  SEXPTYPE type_;
  SEXP dataSEXP_;
  PROTECT_INDEX index_;
  R_xlen_t size_;
  R_xlen_t capacity_;
};

SEXP readString(const char* data, index_type size)
{
  r::Protect protect;
  SEXP resultSEXP = protect(Rf_allocVector(STRSXP, 1));
  SET_STRING_ELT(resultSEXP, 0, createChar(data, data + size));
  return resultSEXP;
}

SEXP readBytes(const char* data, index_type size)
{
  return createRaw(data, data + size);
}

SEXP readLinesAs(SEXPTYPE type, const char* data, index_type size)
{
  if (size == 0)
    return Rf_allocVector(type, 0);

  // a file cannot have more lines than bytes
  LineCollector collector(type, size < 1024 ? size : 1024);
  detail::MemoryMappedReader::read_lines(data, size, collector);
  return collector.finish();
}

SEXP readLines(const char* data, index_type size)
{
  return readLinesAs(STRSXP, data, size);
}

SEXP readLinesBytes(const char* data, index_type size)
{
  return readLinesAs(VECSXP, data, size);
}

typedef SEXP (*Reader)(const char* data, index_type size);

struct ReadTask
{
  MappedFile* pFile;
  Reader reader;
};

SEXP runReadTask(void* data)
{
  ReadTask* pTask = static_cast<ReadTask*>(data);

  MappedFile* pFile = pTask->pFile;
  if (!pFile->open())
  {
    Rf_warning("Failed to read file");
    return R_NilValue;
  }

  return pTask->reader(pFile->data(), pFile->size());
}

void releaseMappedFile(void* data)
{
  delete static_cast<MappedFile*>(data);
}

SEXP readFile(SEXP absolutePathSEXP, Reader reader)
{
  const char* absolutePath = CHAR(STRING_ELT(absolutePathSEXP, 0));

  ReadTask task;
  task.reader = reader;
  task.pFile = new (std::nothrow) MappedFile(absolutePath);
  if (task.pFile == NULL)
    Rf_error("Failed to allocate memory");

  return R_ExecWithCleanup(
    runReadTask,
    &task,
    releaseMappedFile,
    task.pFile
  );
}

} // anonymous namespace
} // namespace sourcetools

extern "C" SEXP sourcetools_read(SEXP absolutePathSEXP)
{
  return sourcetools::readFile(absolutePathSEXP, sourcetools::readString);
}

extern "C" SEXP sourcetools_read_lines(SEXP absolutePathSEXP)
{
  return sourcetools::readFile(absolutePathSEXP, sourcetools::readLines);
}

extern "C" SEXP sourcetools_read_bytes(SEXP absolutePathSEXP)
{
  return sourcetools::readFile(absolutePathSEXP, sourcetools::readBytes);
}

extern "C" SEXP sourcetools_read_lines_bytes(SEXP absolutePathSEXP)
{
  return sourcetools::readFile(absolutePathSEXP, sourcetools::readLinesBytes);
}
