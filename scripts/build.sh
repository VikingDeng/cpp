rm -rf build
mkdir build && cd build
cmake -DCMAKE_CXX_COMPILER=clang++ \
      -DCMAKE_BUILD_TYPE=Release \
      -DHAVE_STD_REGEX=ON \
      -DRUN_HAVE_GNU_POSIX_REGEX=0 \
      -DRUN_HAVE_POSIX_REGEX=0 \
      ..
make
