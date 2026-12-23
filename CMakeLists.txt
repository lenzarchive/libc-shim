cmake_minimum_required (VERSION 2.6...4.0.0)

project(libc-shim LANGUAGES C CXX)

add_library(libc-shim src/common.cpp src/pthreads.cpp src/pthreads.h src/meta.h src/common.h src/semaphore.cpp src/semaphore.h src/network.cpp src/network.h src/dirent.cpp src/dirent.h src/cstdio.cpp src/cstdio.h src/errno.cpp src/errno.h src/ctype_data.h src/ctype_data.cpp src/bionic/strlcpy.cpp src/stat.cpp src/stat.h src/file_misc.cpp src/file_misc.h src/sysconf.cpp src/sysconf.h src/system_properties.cpp src/system_properties.h src/iorewrite.cpp src/iorewrite.h src/statvfs.h src/statvfs.cpp src/sched.h src/sched.cpp src/libm.cpp)
target_include_directories(libc-shim PUBLIC include/)
target_link_libraries(libc-shim PRIVATE logger)

if(APPLE OR FREEBSD)
    target_link_libraries(libc-shim PRIVATE epoll-shim)
endif()

if(APPLE AND NOT IS_64BIT)
    target_sources(libc-shim PUBLIC src/bionic/arch-x86/setjmp.S src/bionic/setjmp_cookie.c)
    target_compile_definitions(libc-shim PRIVATE USE_BIONIC_SETJMP)
endif()

if(APPLE)
    target_sources(libc-shim PUBLIC src/osx10_10_compat.c)
endif()

include(CheckCXXSourceCompiles)

check_cxx_source_compiles("
    #include <atomic>
    struct A {
        long long a;
        void* wrapper;
        long long b;
    };
    int main() {
        std::atomic<A> a;
        auto a2 = a.load();
        auto a3 = a2;
        a3.wrapper = &a;
        return a.compare_exchange_strong(a2, a3, std::memory_order_relaxed, std::memory_order_relaxed) ? 0 : 1;
    }
" HAVE_ATOMICS_WITHOUT_LIB)

# Link atomic library if needed
if(NOT HAVE_ATOMICS_WITHOUT_LIB)
    target_link_libraries(libc-shim PRIVATE atomic)
endif()

if(WIN32)
    target_include_directories(libc-shim BEFORE PRIVATE src/win32)
    target_sources(libc-shim PRIVATE src/win32/dirent_win.cpp src/win32/va.cpp src/win32/wchar32.cpp src/win32/time_win.cpp src/win32/fdops.cpp src/win32/net_win.cpp src/win32/ifaddrs_win.cpp src/win32/linux_syscall.cpp src/win32/pairip_reloc_repair.cpp src/win32/pairip_trace.cpp src/abi.cpp)
    target_compile_options(libc-shim PRIVATE -include ${CMAKE_CURRENT_SOURCE_DIR}/src/win32/compat.h)
    target_link_libraries(libc-shim PRIVATE ws2_32 iphlpapi)
    add_executable(libc-shim-test tests/win_test.cpp)
    target_link_libraries(libc-shim-test PRIVATE libc-shim)
    target_compile_options(libc-shim-test PRIVATE -O0)
    target_link_options(libc-shim-test PRIVATE -static-libgcc -static-libstdc++)
    if(TARGET linker)
        target_compile_definitions(libc-shim PRIVATE LIBC_SHIM_LOADER_TLS)
        target_link_libraries(libc-shim-test PRIVATE linker)
        add_executable(libc-shim-linker-test tests/linker_test.cpp)
        target_include_directories(libc-shim-linker-test PRIVATE tests)
        target_link_libraries(libc-shim-linker-test PRIVATE libc-shim linker)
        target_compile_options(libc-shim-linker-test PRIVATE -O0)
        target_link_options(libc-shim-linker-test PRIVATE -static-libgcc -static-libstdc++)
    endif()
endif()
