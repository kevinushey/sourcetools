context("Reader")

files <- list.files(
  pattern = "[.]R$",
  full.names = TRUE,
  include.dirs = FALSE
)

test_that("read_lines and readLines agree on output", {
  for (file in files) {
    r <- readLines(file, warn = FALSE, encoding = "UTF-8")
    s <- sourcetools::read_lines(file)
    expect_identical(r, s)
  }
})

test_that("read and readChar agree on output", {
  for (file in files) {
    r <- readChar(file, file.info(file)$size, TRUE)
    Encoding(r) <- "UTF-8"
    s <- sourcetools::read(file)
    expect_identical(r, s)
  }
})

test_that("read_bytes and readBin agree on output", {
  for (file in files) {
    r <- readBin(file, "raw", file.info(file)$size)
    s <- sourcetools::read_bytes(file)
    expect_identical(r, s)
  }
})

test_that("read_lines_bytes and read_lines agree on output", {
  for (file in files) {
    r <- lapply(sourcetools::read_lines(file), charToRaw)
    s <- sourcetools::read_lines_bytes(file)
    expect_identical(r, s)
  }
})

test_that("empty files can be read", {

  file <- tempfile()
  on.exit(unlink(file), add = TRUE)
  file.create(file)

  expect_identical(read(file), "")
  expect_identical(read_bytes(file), raw())
  expect_identical(read_lines(file), character())
  expect_identical(read_lines_bytes(file), list())

})

test_that("read_lines can read files with many lines", {

  file <- tempfile()
  on.exit(unlink(file), add = TRUE)

  # sizes around the reader's initial line capacity, and well beyond it
  for (n in c(1023L, 1024L, 1025L, 2048L, 10000L)) {
    text <- as.character(seq_len(n))
    writeLines(text, con = file)
    expect_identical(read_lines(file), text)
    expect_identical(read_lines_bytes(file), lapply(text, charToRaw))
  }

})

test_that("the file is closed when its contents cannot be converted", {

  skip_if_not(dir.exists("/dev/fd"))

  file <- tempfile()
  on.exit(unlink(file), add = TRUE)
  writeBin(as.raw(c(0x61, 0x00, 0x62, 0x0a)), file)

  before <- list.files("/dev/fd")
  expect_error(read(file), "embedded nul")
  expect_error(read_lines(file), "embedded nul")
  after <- list.files("/dev/fd")

  expect_identical(before, after)

})

test_that("read_lines can handle '\\r' line endings", {

  file <- tempfile()
  on.exit(unlink(file), add = TRUE)

  text <- "this\ris\rsome\rtext"
  writeLines(text, con = file, useBytes = TRUE)

  r <- readLines(file)
  s <- read_lines(file)
  expect_identical(r, s)

})

test_that("read_lines can handle '\\r\\n' line endings", {

  file <- tempfile()
  on.exit(unlink(file), add = TRUE)

  text <- "this\r\nis\r\nsome\r\ntext\r"
  writeBin(charToRaw(text), file)

  r <- readLines(file)
  s <- read_lines(file)
  expect_identical(r, s)

})

test_that("read_lines can handle mixed line endings", {

  file <- tempfile()
  on.exit(unlink(file), add = TRUE)

  text <- "this\ris\nsome\r\ntext\r"
  writeBin(charToRaw(text), file)

  r <- readLines(file)
  s <- read_lines(file)
  expect_identical(r, s)

})
