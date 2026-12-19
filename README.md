# IT4062 – Ứng dụng quản lý đặt chỗ thư viện trực tuyến

Project môn Thực hành Lập trình mạng (IT4062). Server C đa luồng (pthread), client dòng lệnh dùng `select()`, giao thức text tự thiết kế qua TCP.


## Cài đặt (Ubuntu 22.04/24.04 hoặc WSL2)

```sh
sudo apt install build-essential cmake lcov libsqlite3-dev libssl-dev netcat-openbsd valgrind sqlite3
```

## Build và chạy test

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Đo coverage:

```sh
cmake -S . -B build-cov -DENABLE_COVERAGE=ON
cmake --build build-cov
ctest --test-dir build-cov
lcov --capture --directory build-cov --output-file coverage.info
genhtml coverage.info --output-directory coverage
```
