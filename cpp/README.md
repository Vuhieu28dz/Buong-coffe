# BuyFood — Code C++ nộp kèm (Topic 18: E-commerce Product Search and Sorting System)

File code C++ của quán đồ uống Buông: 15 món (ID 101–115), tìm kiếm tuyến tính +
nhị phân theo tên/mã, 6 thuật toán sắp xếp theo giá/tên/số bán, Top 3 đắt nhất và
Top 3 bán chạy nhất (heap sort). Khớp với báo cáo (bản tiếng Việt 27 trang và
bản tiếng Anh 28 trang, tháng 11/2026).

## File trong thư mục này

- `BuyFood-main.cpp` — toàn bộ code C++ (dữ liệu, thuật toán, demo console, server HTTP)
- `httplib.h` — thư viện HTTP header-only (cpp-httplib, MIT License). BẮT BUỘC nộp
  kèm chung thư mục vì code có `#include "httplib.h"`; nộp một mình file .cpp thì
  không biên dịch được.

## Biên dịch và chạy

```bash
# Windows (MinGW-w64, trong thư mục này)
g++ -std=c++17 -O2 BuyFood-main.cpp -o server.exe -lws2_32
server.exe demo        # chạy demo trên console, không mở server
server.exe             # chạy server tại http://localhost:8080

# Linux / macOS
g++ -std=c++17 -O2 -pthread BuyFood-main.cpp -o server
./server demo
./server
```

Demo in ra: linear search "tra sua" -> 4 món, binary search id 103 -> Ca phe sua da,
Top 3 bán chạy / đắt nhất và bảng benchmark n = 1000.

## Lưu ý

- Gói `Ecommerce-Search-Sort.zip` cũ (13/11) chứa bản mẫu ShopEase generic
  (đồ điện tử, giá $) — KHÔNG dùng gói đó để nộp, vì dữ liệu trong đó khác hẳn
  báo cáo và web Buông.
- Web Buông (Next.js) chạy bản TypeScript port 1-1 của các thuật toán này ngay
  trong trình duyệt, không gọi server C++; hai bản dùng chung dữ liệu 15 món
  nên kết quả đối chiếu được với nhau.
