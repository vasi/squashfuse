COMPRESSION_LIBS = $(ZLIB_LIBS) $(XZ_LIBS) $(LZO_LIBS) $(LZ4_LIBS) $(ZSTD_LIBS)

ACLOCAL_AMFLAGS = -I m4 --install

# Suppress AppleDouble
if MAKE_EXPORT
export COPYFILE_DISABLE = 1
endif

dist_man_MANS =
EXTRA_DIST = gen_swap.sh autogen.sh LICENSE CONFIGURATION PLATFORMS NEWS win

bin_PROGRAMS =
noinst_PROGRAMS =
lib_LTLIBRARIES = 
noinst_LTLIBRARIES =

pkgincludedir = @includedir@/squashfuse
pkginclude_HEADERS = squashfuse.h squashfs_fs.h \
	cache.h common.h decompress.h dir.h file.h fs.h stack.h table.h \
	traverse.h util.h xattr.h
nodist_pkginclude_HEADERS = config.h
pkgconfigdir = @pkgconfigdir@
pkgconfig_DATA 	= squashfuse.pc

# Convenience lib to we get static executables
noinst_LTLIBRARIES += libsquashfuse_convenience.la
libsquashfuse_convenience_la_SOURCES = swap.c cache.c table.c dir.c file.c fs.c \
	decompress.c xattr.c hash.c stack.c traverse.c util.c \
	nonstd-pread.c nonstd-stat.c cache_mt.c \
	squashfs_fs.h common.h nonstd-internal.h nonstd.h swap.h cache.h table.h \
	dir.h file.h decompress.h xattr.h squashfuse.h hash.h stack.h traverse.h \
	util.h fs.h
libsquashfuse_convenience_la_CPPFLAGS = $(ZLIB_CPPFLAGS) $(XZ_CPPFLAGS) $(LZO_CPPFLAGS) \
	$(LZ4_CPPFLAGS) $(ZSTD_CPPFLAGS) $(FUSE_CPPFLAGS)
libsquashfuse_convenience_la_LIBADD = $(COMPRESSION_LIBS)

# Main library: libsquashfuse
lib_LTLIBRARIES += libsquashfuse.la
libsquashfuse_la_SOURCES =
libsquashfuse_la_CPPFLAGS = $(ZLIB_CPPFLAGS) $(XZ_CPPFLAGS) $(LZO_CPPFLAGS) \
	$(LZ4_CPPFLAGS) $(ZSTD_CPPFLAGS) $(FUSE_CPPFLAGS)
libsquashfuse_la_LIBADD = libsquashfuse_convenience.la

if SQ_WANT_FUSE
# Helper for FUSE clients: libfuseprivate
libfuseprivate_la_SOURCES = fuseprivate.c nonstd-makedev.c nonstd-enoattr.c \
	fuseprivate.h stat.h stat.c
libfuseprivate_la_CPPFLAGS = $(FUSE_CPPFLAGS)
libfuseprivate_la_LIBADD = $(COMPRESSION_LIBS) $(FUSE_LIBS)
noinst_LTLIBRARIES += libfuseprivate.la
endif

# High-level squashfuse
if SQ_WANT_HIGHLEVEL
bin_PROGRAMS += squashfuse
squashfuse_SOURCES = hl.c
squashfuse_CPPFLAGS = $(ZLIB_CPPFLAGS) $(XZ_CPPFLAGS) $(LZO_CPPFLAGS) \
	$(LZ4_CPPFLAGS) $(ZSTD_CPPFLAGS) $(FUSE_CPPFLAGS)
squashfuse_LDADD = libsquashfuse_convenience.la libfuseprivate.la $(COMPRESSION_LIBS) $(FUSE_LIBS)
dist_man_MANS += squashfuse.1
endif

# Low-level squashfuse_ll, if supported
if SQ_WANT_LOWLEVEL

# convenience lib so we can link squashfuse_ll statically
noinst_LTLIBRARIES += libsquashfuse_ll_convenience.la
libsquashfuse_ll_convenience_la_SOURCES = ll.c ll_inode.c nonstd-daemon.c
libsquashfuse_ll_convenience_la_CPPFLAGS = $(ZLIB_CPPFLAGS) $(XZ_CPPFLAGS) $(LZO_CPPFLAGS) \
	$(LZ4_CPPFLAGS) $(ZSTD_CPPFLAGS) $(FUSE_CPPFLAGS)
libsquashfuse_ll_convenience_la_LIBADD = libsquashfuse_convenience.la libfuseprivate.la

# squashfuse_ll library we will install
lib_LTLIBRARIES += libsquashfuse_ll.la
libsquashfuse_ll_la_SOURCES =
libsquashfuse_ll_la_CPPFLAGS = $(ZLIB_CPPFLAGS) $(XZ_CPPFLAGS) $(LZO_CPPFLAGS) \
	$(LZ4_CPPFLAGS) $(ZSTD_CPPFLAGS) $(FUSE_CPPFLAGS)
libsquashfuse_ll_la_LIBADD = libsquashfuse_ll_convenience.la $(COMPRESSION_LIBS) $(FUSE_LIBS)

# squashfuse_ll binary that's statically linked against internal libs
bin_PROGRAMS += squashfuse_ll
squashfuse_ll_SOURCES = ll_main.c
squashfuse_ll_CPPFLAGS = $(ZLIB_CPPFLAGS) $(XZ_CPPFLAGS) $(LZO_CPPFLAGS) \
	$(LZ4_CPPFLAGS) $(ZSTD_CPPFLAGS) $(FUSE_CPPFLAGS)
squashfuse_ll_LDADD = libsquashfuse_ll_convenience.la $(COMPRESSION_LIBS) $(FUSE_LIBS)

dist_man_MANS += squashfuse_ll.1
pkgconfig_DATA += squashfuse_ll.pc
pkginclude_HEADERS += ll.h
endif


if SQ_WANT_DEMO
# Sample program squashfuse_ls
noinst_PROGRAMS += squashfuse_ls
squashfuse_ls_SOURCES = ls.c
squashfuse_ls_LDADD = libsquashfuse.la $(COMPRESSION_LIBS)
# Sample program squashfuse_extract
noinst_PROGRAMS += squashfuse_extract
squashfuse_extract_CPPFLAGS = $(FUSE_CPPFLAGS)
squashfuse_extract_SOURCES = extract.c stat.h stat.c nonstd-makedev.c nonstd-symlink.c
squashfuse_extract_LDADD = libsquashfuse.la $(COMPRESSION_LIBS) \
  $(FUSE_LIBS)
endif

TEST_SUITE_LOG = tests/test-suite.log
TEST_EXTENSIONS = .sh .multithreaded .singlethreaded
MULTITHREADED_LOG_COMPILER = $(SHELL) tests/ll-smoke.sh
SINGLETHREADED_LOG_COMPILER = $(SHELL) tests/ll-smoke.sh -s
TESTS =
check_PROGRAMS =
if SQ_ZLIB_TESTS
TESTS += tests/malformedtest
check_PROGRAMS += tests/malformedtest
tests_malformedtest_SOURCES = tests/malformedtest.c
tests_malformedtest_LDADD = libsquashfuse.la $(COMPRESSION_LIBS)
endif
if SQ_FUSE_TESTS
TESTS += $(SQ_SMOKE_TESTS)
TESTS += tests/notify_test.sh
if MULTITHREADED
# I know this test looks backwards, but the default smoke test is multithreaded
# when threading is enabled. So we additionally run a singlethreaded test in
# that case.
TESTS += $(SQ_SMOKE_ST_TESTS)
endif
if SIGTERM_HANDLER
TESTS += tests/umount-test.sh
endif
check_PROGRAMS += tests/cachetest tests/endiantest
tests_cachetest_SOURCES = tests/cachetest.c
tests_cachetest_LDADD = libsquashfuse.la $(COMPRESSION_LIBS)
tests_endiantest_SOURCES = tests/endiantest.c
TESTS += tests/cachetest tests/endiantest
endif
if SQ_FIO_TESTS
TESTS += tests/fio.sh
if MULTITHREADED
TESTS += tests/fio-singlethreaded.sh
endif
endif
if SQ_DEMO_TESTS
TESTS += tests/ls.sh
endif
tests/fixtures/.source-stamp:
	$(AM_V_GEN)mkdir -p tests/fixtures/source/subdir && \
	seq 1 200000 > tests/fixtures/source/comp1 && \
	seq 1 500000 > tests/fixtures/source/comp2 && \
	head -c 200000 /dev/urandom > tests/fixtures/source/rand1 && \
	head -c 17000 /dev/urandom > tests/fixtures/source/rand2 && \
	head -c 23200 /dev/urandom > tests/fixtures/source/subdir/rand4 && \
	head -c 87 /dev/zero > "tests/fixtures/source/z1 with spaces" && \
	touch $@

$(SQ_TEST_SFS): tests/fixtures/.source-stamp
	$(AM_V_GEN)comp=`basename $@ .sfs`; \
	mksquashfs tests/fixtures/source $@ -comp $$comp -no-progress -noappend >/dev/null

tests/fixtures/.fio-source-stamp:
	$(AM_V_GEN)mkdir -p tests/fixtures/fio-source && \
	seq 1 8500000 > tests/fixtures/fio-source/fio1 && \
	head -c 17000 /dev/urandom > tests/fixtures/fio-source/fio2 && \
	seq 1 13000000 > tests/fixtures/fio-source/fio3 && \
	touch $@

tests/fixtures/fio-$(SQ_FAST_COMP).sfs: tests/fixtures/.fio-source-stamp
	$(AM_V_GEN)mksquashfs tests/fixtures/fio-source $@ -comp $(SQ_FAST_COMP) -no-progress -noappend >/dev/null

$(SQ_SMOKE_TESTS): tests/ll-smoke.sh tests/lib.sh
	$(AM_V_GEN)comp=`basename $@ .multithreaded | sed 's/^ll-smoke-mt-//'`; \
	echo "tests/fixtures/$$comp.sfs" > $@

$(SQ_SMOKE_ST_TESTS): tests/ll-smoke.sh tests/lib.sh
	$(AM_V_GEN)comp=`basename $@ .singlethreaded | sed 's/^ll-smoke-st-//'`; \
	echo "tests/fixtures/$$comp.sfs" > $@

tests/ll-smoke-mt-gzip.multithreaded tests/ll-smoke-st-gzip.singlethreaded: tests/fixtures/gzip.sfs
tests/ll-smoke-mt-xz.multithreaded tests/ll-smoke-st-xz.singlethreaded: tests/fixtures/xz.sfs
tests/ll-smoke-mt-lzo.multithreaded tests/ll-smoke-st-lzo.singlethreaded: tests/fixtures/lzo.sfs
tests/ll-smoke-mt-lz4.multithreaded tests/ll-smoke-st-lz4.singlethreaded: tests/fixtures/lz4.sfs
tests/ll-smoke-mt-zstd.multithreaded tests/ll-smoke-st-zstd.singlethreaded: tests/fixtures/zstd.sfs

tests/fio.log tests/fio-singlethreaded.log: tests/fixtures/fio-$(SQ_FAST_COMP).sfs tests/lib.sh
tests/ls.log: $(SQ_TEST_SFS) tests/lib.sh
EXTRA_DIST += tests/fio.sh tests/fio-singlethreaded.sh tests/ls.sh tests/notify_test.sh

clean-local:
	rm -rf tests/fixtures

# Handle generation of swap include files
CLEANFILES = swap.h.inc swap.c.inc $(SQ_SMOKE_TESTS) $(SQ_SMOKE_ST_TESTS)
EXTRA_DIST += swap.h.inc swap.c.inc
$(libsquashfuse_convenience_la_OBJECTS): swap.h.inc
swap.h.inc swap.c.inc: gen_swap.sh squashfs_fs.h Makefile
	SED="$(SED)" $(srcdir)/gen_swap.sh $(srcdir)/squashfs_fs.h

EXTRA_DIST += ci/expected-features/all ci/expected-features/nofio ci/expected-features/demo
