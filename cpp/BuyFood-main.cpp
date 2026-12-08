/*
 * E-commerce Product Search and Sorting System
 * ---------------------------------------------
 * Topic 18 - Searching and Sorting
 *
 * A C++ application that manages products of an online shopping store.
 * It implements:
 *   - Linear search and Binary search (by product name or ID)
 *   - Quick sort, Merge sort, Heap sort, Bubble sort, Insertion sort
 *     and Selection sort (by price, name or popularity)
 *   - Top-N queries: most expensive products, best-selling products
 *
 * The program runs as a small web server (cpp-httplib, header-only):
 * the C++ engine does all searching / sorting, and the website in
 * ../public is the user interface that calls this API.
 *
 * Build :  g++ -std=c++17 -O2 -pthread main.cpp -o server
 * Run   :  ./server            (website at http://localhost:8080)
 *          ./server demo       (console demo, no website)
 */

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#include "httplib.h"

// ---------------------------------------------------------------------------
// Data model
// ---------------------------------------------------------------------------
struct Product {
    int id;              // unique identification number
    std::string name;
    std::string category;
    double price;        // USD
    int sold;            // units sold -> popularity
    int stock;
};

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
static std::string toLower(const std::string& s) {
    std::string r = s;
    for (char& c : r) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return r;
}

static std::string jsonEscape(const std::string& s) {
    std::string r;
    for (char c : s) {
        if (c == '"') r += "\\\"";
        else if (c == '\\') r += "\\\\";
        else r += c;
    }
    return r;
}

static std::string productToJson(const Product& p) {
    return "{\"id\":" + std::to_string(p.id) +
           ",\"name\":\"" + jsonEscape(p.name) +
           "\",\"category\":\"" + jsonEscape(p.category) +
           "\",\"price\":" + std::to_string(p.price) +
           ",\"sold\":" + std::to_string(p.sold) +
           ",\"stock\":" + std::to_string(p.stock) + "}";
}

static std::string productsToJson(const std::vector<Product>& v) {
    std::string r = "[";
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) r += ",";
        r += productToJson(v[i]);
    }
    return r + "]";
}

// ---------------------------------------------------------------------------
// Sample data (24 products, 5 categories)
// ---------------------------------------------------------------------------
// Sample data (15 drinks of the BuyFood shop, 5 categories).
// Prices in VND; "sold" is the number of cups sold in one week.
// Same data as the BuyFood website (app/page.tsx).
static std::vector<Product> seedProducts() {
    return {
        {101, "Tra sua tran chau duong den", "Tra sua", 35000, 186, 40},
        {102, "Tra sua matcha", "Matcha", 38000, 142, 35},
        {103, "Ca phe sua da", "Ca phe", 25000, 168, 50},
        {104, "Ca phe den da", "Ca phe", 20000, 96, 50},
        {105, "Tra dao cam sa", "Tra trai cay", 32000, 128, 30},
        {106, "Tra chanh mat ong", "Tra trai cay", 25000, 87, 40},
        {107, "Matcha latte da", "Matcha", 42000, 119, 30},
        {108, "Tra sua thai xanh", "Tra sua", 35000, 104, 35},
        {109, "Sinh to bo", "Sinh to & Nuoc ep", 40000, 76, 25},
        {110, "Nuoc ep cam tuoi", "Sinh to & Nuoc ep", 30000, 93, 30},
        {111, "Tra sua khoai mon", "Tra sua", 38000, 88, 30},
        {112, "Ca phe bac xiu", "Ca phe", 28000, 121, 40},
        {113, "Tra vai hat sen", "Tra trai cay", 36000, 64, 25},
        {114, "Sua tuoi tran chau duong den", "Tra sua", 32000, 97, 35},
        {115, "Matcha da xay", "Matcha", 45000, 71, 25},
    };
}

// ---------------------------------------------------------------------------
// Searching
// ---------------------------------------------------------------------------
// Linear search by name (substring, case-insensitive). Returns the indices
// of all matching products. Complexity: O(n).
static std::vector<int> linearSearchByName(const std::vector<Product>& v,
                                           const std::string& query,
                                           long long& comparisons) {
    std::vector<int> result;
    const std::string q = toLower(query);
    comparisons = 0;
    for (size_t i = 0; i < v.size(); ++i) {
        ++comparisons;
        if (toLower(v[i].name).find(q) != std::string::npos)
            result.push_back(static_cast<int>(i));
    }
    return result;
}

// Linear search by ID (exact match). Complexity: O(n).
static int linearSearchById(const std::vector<Product>& v, int id,
                            long long& comparisons) {
    comparisons = 0;
    for (size_t i = 0; i < v.size(); ++i) {
        ++comparisons;
        if (v[i].id == id) return static_cast<int>(i);
    }
    return -1;
}

// Binary search by ID. The input vector MUST be sorted by id ascending.
// Complexity: O(log n).
static int binarySearchById(const std::vector<Product>& sorted, int id,
                            long long& comparisons) {
    comparisons = 0;
    int left = 0, right = static_cast<int>(sorted.size()) - 1;
    while (left <= right) {
        ++comparisons;
        int mid = left + (right - left) / 2;
        if (sorted[mid].id == id) return mid;
        if (sorted[mid].id < id) left = mid + 1;
        else right = mid - 1;
    }
    return -1;
}

// Binary search by name (exact match, case-insensitive). The input vector
// MUST be sorted by name ascending. Complexity: O(log n).
static int binarySearchByName(const std::vector<Product>& sorted,
                              const std::string& query,
                              long long& comparisons) {
    comparisons = 0;
    const std::string q = toLower(query);
    int left = 0, right = static_cast<int>(sorted.size()) - 1;
    while (left <= right) {
        ++comparisons;
        int mid = left + (right - left) / 2;
        std::string midName = toLower(sorted[mid].name);
        if (midName == q) return mid;
        if (midName < q) left = mid + 1;
        else right = mid - 1;
    }
    return -1;
}

// ---------------------------------------------------------------------------
// Sorting (all implemented by hand; comparators keep them reusable)
// ---------------------------------------------------------------------------
using Cmp = bool (*)(const Product&, const Product&);

static bool byPriceAsc(const Product& a, const Product& b) { return a.price < b.price; }
static bool byPriceDesc(const Product& a, const Product& b) { return a.price > b.price; }
static bool byNameAsc(const Product& a, const Product& b) { return toLower(a.name) < toLower(b.name); }
static bool bySoldDesc(const Product& a, const Product& b) { return a.sold > b.sold; }
static bool byIdAsc(const Product& a, const Product& b) { return a.id < b.id; }

// Quick sort. Average O(n log n), worst O(n^2).
static int partition(std::vector<Product>& v, int low, int high, Cmp cmp) {
    Product pivot = v[high];
    int i = low - 1;
    for (int j = low; j < high; ++j) {
        if (cmp(v[j], pivot)) {
            ++i;
            std::swap(v[i], v[j]);
        }
    }
    std::swap(v[i + 1], v[high]);
    return i + 1;
}
static void quickSort(std::vector<Product>& v, int low, int high, Cmp cmp) {
    if (low < high) {
        int p = partition(v, low, high, cmp);
        quickSort(v, low, p - 1, cmp);
        quickSort(v, p + 1, high, cmp);
    }
}

// Merge sort (stable). Always O(n log n).
static void merge(std::vector<Product>& v, int left, int mid, int right, Cmp cmp) {
    std::vector<Product> tmp;
    int i = left, j = mid + 1;
    while (i <= mid && j <= right) {
        if (cmp(v[i], v[j])) tmp.push_back(v[i++]);
        else tmp.push_back(v[j++]);
    }
    while (i <= mid) tmp.push_back(v[i++]);
    while (j <= right) tmp.push_back(v[j++]);
    for (size_t k = 0; k < tmp.size(); ++k) v[left + static_cast<int>(k)] = tmp[k];
}
static void mergeSort(std::vector<Product>& v, int left, int right, Cmp cmp) {
    if (left < right) {
        int mid = left + (right - left) / 2;
        mergeSort(v, left, mid, cmp);
        mergeSort(v, mid + 1, right, cmp);
        merge(v, left, mid, right, cmp);
    }
}

// Heap sort. Always O(n log n). Natural fit for "most popular first".
static void heapify(std::vector<Product>& v, int n, int i, Cmp cmp) {
    int largest = i, l = 2 * i + 1, r = 2 * i + 2;
    if (l < n && cmp(v[largest], v[l])) largest = l;
    if (r < n && cmp(v[largest], v[r])) largest = r;
    if (largest != i) {
        std::swap(v[i], v[largest]);
        heapify(v, n, largest, cmp);
    }
}
static void heapSort(std::vector<Product>& v, Cmp cmp) {
    int n = static_cast<int>(v.size());
    for (int i = n / 2 - 1; i >= 0; --i) heapify(v, n, i, cmp);
    for (int i = n - 1; i > 0; --i) {
        std::swap(v[0], v[i]);
        heapify(v, i, 0, cmp);
    }
}

// Bubble sort. O(n^2) - simple, only sensible for small lists.
static void bubbleSort(std::vector<Product>& v, Cmp cmp) {
    int n = static_cast<int>(v.size());
    for (int i = 0; i < n - 1; ++i)
        for (int j = 0; j < n - i - 1; ++j)
            if (cmp(v[j + 1], v[j])) std::swap(v[j], v[j + 1]);
}

// Insertion sort. O(n^2) - fast on nearly-sorted data.
static void insertionSort(std::vector<Product>& v, Cmp cmp) {
    int n = static_cast<int>(v.size());
    for (int i = 1; i < n; ++i) {
        Product key = v[i];
        int j = i - 1;
        while (j >= 0 && cmp(key, v[j])) {
            v[j + 1] = v[j];
            --j;
        }
        v[j + 1] = key;
    }
}

// Selection sort. O(n^2) - minimal number of swaps.
static void selectionSort(std::vector<Product>& v, Cmp cmp) {
    int n = static_cast<int>(v.size());
    for (int i = 0; i < n - 1; ++i) {
        int best = i;
        for (int j = i + 1; j < n; ++j)
            if (cmp(v[j], v[best])) best = j;
        if (best != i) std::swap(v[i], v[best]);
    }
}

// Dispatch by algorithm name.
static void sortBy(std::vector<Product>& v, const std::string& algo, Cmp cmp) {
    if (v.empty()) return;
    if (algo == "merge") mergeSort(v, 0, static_cast<int>(v.size()) - 1, cmp);
    else if (algo == "heap") heapSort(v, cmp);
    else if (algo == "bubble") bubbleSort(v, cmp);
    else if (algo == "insertion") insertionSort(v, cmp);
    else if (algo == "selection") selectionSort(v, cmp);
    else quickSort(v, 0, static_cast<int>(v.size()) - 1, cmp);  // default: quick
}

// Top-N helpers (return at most n products, best first).
// Note: heapSort(v, cmp) returns the array ordered so that cmp holds
// between consecutive elements, i.e. heapSort(v, byPriceDesc) already
// yields most-expensive-first, no reverse needed.
static std::vector<Product> topMostExpensive(const std::vector<Product>& v, int n) {
    std::vector<Product> c = v;
    heapSort(c, byPriceDesc);
    if (static_cast<int>(c.size()) > n) c.resize(n);
    return c;
}
static std::vector<Product> topBestSelling(const std::vector<Product>& v, int n) {
    std::vector<Product> c = v;
    heapSort(c, bySoldDesc);
    if (static_cast<int>(c.size()) > n) c.resize(n);
    return c;
}

// ---------------------------------------------------------------------------
// Benchmark: measure searching / sorting on generated data
// ---------------------------------------------------------------------------
static std::vector<Product> generateProducts(int n, unsigned seed) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> price(5.0, 1500.0);
    std::uniform_int_distribution<int> sold(0, 20000);
    std::uniform_int_distribution<int> stock(0, 200);
    std::vector<Product> v;
    v.reserve(n);
    for (int i = 0; i < n; ++i) {
        v.push_back({1000 + i, "Product " + std::to_string(1000 + i),
                     "Generated", price(rng), sold(rng), stock(rng)});
    }
    return v;
}

template <typename F>
static long long timeMicro(F&& f) {
    auto t0 = std::chrono::steady_clock::now();
    f();
    auto t1 = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
}

static std::string benchmarkJson(int n) {
    std::vector<Product> base = generateProducts(n, 42);

    // --- searching: worst case (item that does not exist) ---
    long long cmpLin = 0, cmpBin = 0;
    long long tLin = timeMicro([&] { linearSearchById(base, -1, cmpLin); });
    std::vector<Product> byId = base;
    quickSort(byId, 0, static_cast<int>(byId.size()) - 1, byIdAsc);
    long long tBin = timeMicro([&] { binarySearchById(byId, -1, cmpBin); });

    // --- sorting: same data, every algorithm, timed separately ---
    auto timedSort = [&](const std::string& algo, Cmp cmp) {
        std::vector<Product> c = base;
        return timeMicro([&] { sortBy(c, algo, cmp); });
    };
    long long tQuick = timedSort("quick", byPriceAsc);
    long long tMerge = timedSort("merge", byPriceAsc);
    long long tHeap = timedSort("heap", byPriceAsc);
    long long tBubble = timedSort("bubble", byPriceAsc);
    long long tInsert = timedSort("insertion", byPriceAsc);
    long long tSelect = timedSort("selection", byPriceAsc);

    return "{\"size\":" + std::to_string(n) +
           ",\"search\":{\"linear_us\":" + std::to_string(tLin) +
           ",\"binary_us\":" + std::to_string(tBin) +
           ",\"linear_comparisons\":" + std::to_string(cmpLin) +
           ",\"binary_comparisons\":" + std::to_string(cmpBin) + "}" +
           ",\"sort_us\":{\"quick\":" + std::to_string(tQuick) +
           ",\"merge\":" + std::to_string(tMerge) +
           ",\"heap\":" + std::to_string(tHeap) +
           ",\"bubble\":" + std::to_string(tBubble) +
           ",\"insertion\":" + std::to_string(tInsert) +
           ",\"selection\":" + std::to_string(tSelect) + "}}";
}

// ---------------------------------------------------------------------------
// Console demo (./server demo) - shows the algorithms without the website
// ---------------------------------------------------------------------------
static void runConsoleDemo() {
    std::vector<Product> products = seedProducts();
    std::cout << "=== E-commerce Product Search and Sorting System ===\n";
    std::cout << "Products loaded: " << products.size() << "\n\n";

    long long cmp = 0;
    auto hits = linearSearchByName(products, "tra sua", cmp);
    std::cout << "[Linear search] 'tra sua' -> " << hits.size()
              << " hit(s), " << cmp << " comparisons\n";

    std::vector<Product> byId = products;
    quickSort(byId, 0, static_cast<int>(byId.size()) - 1, byIdAsc);
    int pos = binarySearchById(byId, 103, cmp);
    std::cout << "[Binary search] id 103 -> "
              << (pos >= 0 ? byId[pos].name : "not found")
              << ", " << cmp << " comparisons\n\n";

    std::vector<Product> byPrice = products;
    quickSort(byPrice, 0, static_cast<int>(byPrice.size()) - 1, byPriceAsc);
    std::cout << "[Quick sort by price] cheapest: " << byPrice.front().name
              << " (" << static_cast<long long>(byPrice.front().price) << " VND)\n";

    std::vector<Product> byName = products;
    mergeSort(byName, 0, static_cast<int>(byName.size()) - 1, byNameAsc);
    std::cout << "[Merge sort by name] first: " << byName.front().name << "\n";

    auto best = topBestSelling(products, 3);
    std::cout << "\n[Top 3 best-selling]\n";
    for (const auto& p : best)
        std::cout << "  - " << p.name << " (" << p.sold << " sold)\n";
    auto expensive = topMostExpensive(products, 3);
    std::cout << "[Top 3 most expensive]\n";
    for (const auto& p : expensive)
        std::cout << "  - " << p.name << " (" << static_cast<long long>(p.price) << " VND)\n";

    std::cout << "\n[Benchmark, n=1000]\n" << benchmarkJson(1000) << "\n";
}

// ---------------------------------------------------------------------------
// Web server (the C++ application + JSON API)
// ---------------------------------------------------------------------------
static int nextId(const std::vector<Product>& v) {
    int m = 100;
    for (const auto& p : v) m = std::max(m, p.id);
    return m + 1;
}

// Minimal JSON field reader (flat objects with string / number values).
static std::string jsonField(const std::string& body, const std::string& key) {
    std::string pat = "\"" + key + "\"";
    size_t pos = body.find(pat);
    if (pos == std::string::npos) return "";
    pos = body.find(':', pos + pat.size());
    if (pos == std::string::npos) return "";
    ++pos;
    while (pos < body.size() && (body[pos] == ' ' || body[pos] == '\t')) ++pos;
    if (pos < body.size() && body[pos] == '"') {
        size_t end = body.find('"', pos + 1);
        return end == std::string::npos ? "" : body.substr(pos + 1, end - pos - 1);
    }
    size_t end = body.find_first_of(",}", pos);
    return end == std::string::npos ? "" : body.substr(pos, end - pos);
}

int main(int argc, char* argv[]) {
    if (argc > 1 && std::string(argv[1]) == "demo") {
        runConsoleDemo();
        return 0;
    }

    std::vector<Product> products = seedProducts();
    httplib::Server svr;

    // Static website files: serve ./public if it exists (running from the
    // project root), otherwise ../public (running from the src folder).
    // This way the server works no matter which folder VS Code starts it in.
    {
        std::ifstream probe("./public/index.html");
        if (probe.good()) svr.set_mount_point("/", "./public");
        else svr.set_mount_point("/", "../public");
    }

    // GET /api/products?sort=price_asc|price_desc|name|sold&algo=quick|merge|
    //       heap|bubble|insertion|selection&category=Electronics&q=...
    svr.Get("/api/products", [&](const httplib::Request& req, httplib::Response& res) {
        std::vector<Product> v = products;
        std::string category = req.get_param_value("category");
        if (!category.empty()) {
            v.erase(std::remove_if(v.begin(), v.end(), [&](const Product& p) {
                        return toLower(p.category) != toLower(category);
                    }),
                    v.end());
        }
        std::string sort = req.get_param_value("sort");
        std::string algo = req.get_param_value("algo");
        if (algo.empty()) algo = "quick";
        Cmp cmp = byPriceAsc;
        if (sort == "price_desc") cmp = byPriceDesc;
        else if (sort == "name") cmp = byNameAsc;
        else if (sort == "sold") cmp = bySoldDesc;
        else if (sort == "price_asc") cmp = byPriceAsc;
        if (!sort.empty()) sortBy(v, algo, cmp);
        res.set_content(productsToJson(v), "application/json");
    });

    // GET /api/products/<id>
    svr.Get(R"(/api/products/(\d+))", [&](const httplib::Request& req, httplib::Response& res) {
        int id = std::stoi(req.matches[1]);
        long long cmp = 0;
        int pos = linearSearchById(products, id, cmp);
        if (pos < 0) {
            res.status = 404;
            res.set_content("{\"error\":\"product not found\"}", "application/json");
        } else {
            res.set_content(productToJson(products[pos]), "application/json");
        }
    });

    // GET /api/search?q=...&field=name|id&method=linear|binary
    svr.Get("/api/search", [&](const httplib::Request& req, httplib::Response& res) {
        std::string q = req.get_param_value("q");
        std::string field = req.get_param_value("field");
        std::string method = req.get_param_value("method");
        if (field.empty()) field = "name";
        if (method.empty()) method = "linear";
        if (q.empty()) {
            res.set_content("{\"results\":[],\"comparisons\":0,\"time_us\":0,"
                            "\"method\":\"" + method + "\",\"field\":\"" + field + "\"}",
                            "application/json");
            return;
        }
        long long cmp = 0;
        std::vector<Product> results;
        long long us = 0;
        if (field == "id") {
            int id = 0;
            try { id = std::stoi(q); } catch (...) { id = -1; }
            if (method == "binary") {
                std::vector<Product> byId = products;
                quickSort(byId, 0, static_cast<int>(byId.size()) - 1, byIdAsc);
                us = timeMicro([&] {
                    int pos = binarySearchById(byId, id, cmp);
                    if (pos >= 0) results.push_back(byId[pos]);
                });
            } else {
                us = timeMicro([&] {
                    int pos = linearSearchById(products, id, cmp);
                    if (pos >= 0) results.push_back(products[pos]);
                });
            }
        } else {
            if (method == "binary") {
                std::vector<Product> byName = products;
                mergeSort(byName, 0, static_cast<int>(byName.size()) - 1, byNameAsc);
                us = timeMicro([&] {
                    int pos = binarySearchByName(byName, q, cmp);
                    if (pos >= 0) results.push_back(byName[pos]);
                });
            } else {
                us = timeMicro([&] {
                    auto idx = linearSearchByName(products, q, cmp);
                    for (int i : idx) results.push_back(products[i]);
                });
            }
        }
        res.set_content("{\"results\":" + productsToJson(results) +
                        ",\"comparisons\":" + std::to_string(cmp) +
                        ",\"time_us\":" + std::to_string(us) +
                        ",\"method\":\"" + method + "\",\"field\":\"" + field + "\"}",
                        "application/json");
    });

    // GET /api/top/expensive?n=5 and /api/top/bestselling?n=5
    svr.Get("/api/top/expensive", [&](const httplib::Request& req, httplib::Response& res) {
        int n = 5;
        if (!req.get_param_value("n").empty()) n = std::stoi(req.get_param_value("n"));
        res.set_content(productsToJson(topMostExpensive(products, n)), "application/json");
    });
    svr.Get("/api/top/bestselling", [&](const httplib::Request& req, httplib::Response& res) {
        int n = 5;
        if (!req.get_param_value("n").empty()) n = std::stoi(req.get_param_value("n"));
        res.set_content(productsToJson(topBestSelling(products, n)), "application/json");
    });

    // GET /api/stats
    svr.Get("/api/stats", [&](const httplib::Request&, httplib::Response& res) {
        double priceSum = 0;
        long long totalSold = 0;
        for (const auto& p : products) {
            priceSum += p.price;
            totalSold += p.sold;
        }
        double avg = products.empty() ? 0 : priceSum / products.size();
        res.set_content("{\"total\":" + std::to_string(products.size()) +
                        ",\"total_sold\":" + std::to_string(totalSold) +
                        ",\"avg_price\":" + std::to_string(avg) + "}",
                        "application/json");
    });

    // GET /api/benchmark?size=1000
    svr.Get("/api/benchmark", [&](const httplib::Request& req, httplib::Response& res) {
        int n = 1000;
        if (!req.get_param_value("size").empty()) n = std::stoi(req.get_param_value("size"));
        if (n < 10) n = 10;
        if (n > 20000) n = 20000;
        res.set_content(benchmarkJson(n), "application/json");
    });

    // POST /api/products  {name, category, price, sold, stock}
    svr.Post("/api/products", [&](const httplib::Request& req, httplib::Response& res) {
        Product p;
        p.id = nextId(products);
        p.name = jsonField(req.body, "name");
        p.category = jsonField(req.body, "category");
        if (p.category.empty()) p.category = "General";
        try { p.price = std::stod(jsonField(req.body, "price")); } catch (...) { p.price = 0; }
        try { p.sold = std::stoi(jsonField(req.body, "sold")); } catch (...) { p.sold = 0; }
        try { p.stock = std::stoi(jsonField(req.body, "stock")); } catch (...) { p.stock = 0; }
        if (p.name.empty()) {
            res.status = 400;
            res.set_content("{\"error\":\"name is required\"}", "application/json");
            return;
        }
        products.push_back(p);
        res.status = 201;
        res.set_content(productToJson(p), "application/json");
    });

    // DELETE /api/products/<id>
    svr.Delete(R"(/api/products/(\d+))", [&](const httplib::Request& req, httplib::Response& res) {
        int id = std::stoi(req.matches[1]);
        long long cmp = 0;
        int pos = linearSearchById(products, id, cmp);
        if (pos < 0) {
            res.status = 404;
            res.set_content("{\"error\":\"product not found\"}", "application/json");
            return;
        }
        products.erase(products.begin() + pos);
        res.set_content("{\"deleted\":" + std::to_string(id) + "}", "application/json");
    });

    std::cout << "BuyFood server running at http://localhost:8080\n"
              << "Products loaded: " << products.size() << "\n"
              << "Press Ctrl+C to stop.\n";
    svr.listen("0.0.0.0", 8080);
    return 0;
}
