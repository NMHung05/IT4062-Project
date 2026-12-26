# IT4062 – Ứng dụng quản lý đặt chỗ thư viện trực tuyến

Project môn Thực hành Lập trình mạng (IT4062). Server C đa luồng (pthread), client dòng lệnh dùng `select()`, giao thức text tự thiết kế qua TCP.


## Cài đặt (Ubuntu 22.04/24.04 hoặc WSL2)

```sh
sudo apt install build-essential cmake lcov libsqlite3-dev libssl-dev netcat-openbsd sqlite3
```

## Build và chạy test

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Chạy

Chạy từ thư mục gốc của project (server đọc `data/schema.sql` và tạo `data/library.db`):

```sh
./build/server            # cổng mặc định 5500
./build/client            # mở ở terminal khác; hoặc ./build/client <ip> <cổng>
```

Gõ `help` trong client để xem các lệnh. Thử nhanh:

```text
REGISTER nguyenan 123456 Nguyễn Văn An
LOGIN nguyenan 123456
ZONES
```

## Giao diện web

Bật server ở một terminal, rồi chạy ở terminal khác:

```sh
./build/web               # hoặc ./build/web <cổng web> <ip server> <cổng server>
```

Mở http://localhost:8080 để đăng ký, đăng nhập, xem chỗ, giữ chỗ, vào danh sách chờ, xem lịch sử, hủy chỗ và đổi mật khẩu.

## Thử tranh chấp và chịu tải

Bật server ở một terminal, rồi chạy ở terminal khác (công cụ tự tạo tài khoản `u001`…`u100`):

```sh
./build/stress race       # 50 người cùng giữ một ghế, 100 vòng: mỗi vòng chỉ 1 người được
./build/stress load       # 100 kết nối gửi lệnh liên tục trong 60 giây
```

## Đo coverage

```sh
cmake -S . -B build-cov -DENABLE_COVERAGE=ON
cmake --build build-cov
ctest --test-dir build-cov
lcov --capture --directory build-cov --output-file all.info
lcov --extract all.info "$PWD/server/*" "$PWD/client/conn.c" --output-file coverage.info
genhtml coverage.info --output-directory coverage
```

Mở `coverage/index.html` để xem báo cáo.
