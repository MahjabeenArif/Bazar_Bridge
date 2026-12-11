# Semester Project Documentation (DSA – CS – 214 – F26)

> Formatting reminder for final `.docx` submission (per GIKI CS-214-F26 guideline):
> - Font Style: **Times New Roman**
> - Headings: **14 pt**
> - Regular Text: **12 pt**
> - Rename Word file / archive before OneDrive upload as: `<RegNo>_BazaarBridge`

---

## Semester Project Title
**BazaarBridge – A DSA-Powered Multi-Vendor Shopping Marketplace**

## Student Details
| Role | Student Name | Student Reg # | Student Degree |
| --- | --- | --- | --- |
| Student-1 (Frontend & Integration) | ______________________ | __________ | BSCS |
| Student-2 (Backend & DSA Core) | ______________________ | __________ | BSCS |

---

## Main Features
1. **Accounts & Role-Based Authentication**: Buyer and seller registration, secure login, password recovery, and role-based access control.
2. **Seller Storefront & Inventory**: Sellers create shops, publish listings, update prices/discounts/stock, and deactivate items.
3. **Product Catalogue, Search & Sorting**: Hierarchical category browsing, ID/title search (Hash Table, Binary Search, Linear Search), and catalogue sorting (Merge, Insertion, Bubble Sort).
4. **Shopping Cart, Stack Undo & Checkout**: Add/update/remove cart items with LIFO undo history, coupon/delivery pricing calculation, stock validation, and checkout.
5. **Order Fulfillment Queue & State Machine**: FIFO pending order queue processing and graph-validated status progression (`Placed → Confirmed → Packed → Dispatched → Delivered`, plus `Cancelled` and `ReturnRequested → Refunded`).
6. **Verified Ratings & Reviews**: Eligible buyers rate delivered order items (duplicate reviews blocked) and recalculate product averages.
7. **Private Buyer–Seller Chat**: Real-time private conversations stored in singly linked lists with reporting and moderation controls.
8. **Offers, Coupons & Rewards**: Promotional coupons (`DARAZ10`, `FREE50`, `VIP20`) and buyer reward points with Lucky Draw demo.
9. **Admin Moderation & Audit Trail**: Review reported listings/chats/returns, suspend/activate accounts, and persist an immutable admin action log.
10. **Persistent File Storage & Live DSA Viva Inspector**: Automatic startup loading/saving across 12 text files plus a toggleable DSA telemetry drawer.

---

## Types of Users & Requirements

### 1. Buyer
- Will be able to register a buyer account and sign in.
- Will be able to recover a forgotten password using a security question.
- Will be able to browse categories recursively, search products, and sort results.
- Will be able to view product details, related recommendations (Graph BFS/DFS), and recently viewed history.
- Will be able to add items to cart, adjust quantities, undo recent cart actions, apply coupons, and place orders.
- Will be able to track order status, cancel `Placed`/`Confirmed` orders, and request returns on `Delivered` orders.
- Will be able to chat privately with sellers, report suspicious listings/chats, and review delivered purchases.

### 2. Seller
- Will be able to register a seller account with a dedicated storefront (`Shop`).
- Will be able to add, edit, price, restock, and deactivate only their own products.
- Will be able to view incoming orders involving their products and dequeue pending `Placed` orders FIFO.
- Will be able to advance fulfillment statuses (`Confirmed → Packed → Dispatched → Delivered`).
- Will be able to reply to buyers in private conversations.

### 3. Admin
- Will be able to view all user accounts and suspend or reactivate non-admin users.
- Will be able to review reported listings, reported chats, and buyer return/refund requests.
- Will be able to remove policy-violating listings, block abusive chats, or approve refunds.
- Will be able to inspect the persistent Admin Action Audit Log.

---

## Requirements Breakdown

### 1. Accounts & Role-Based Authentication
- **1.1**: Display sign-in, registration, and password-recovery options on the initial interface.
- **1.2**: Validate registration inputs, prevent duplicate emails via `HashTable`, hash passwords/answers using `hashSecret()`, and save records to `data/users.txt`.
- **1.3**: Verify login credentials against hashed values in memory, reject suspended accounts, and issue a session token mapped in `sessionUserByToken_`.
- **1.4**: Enforce role permissions on every backend operation (`Buyer`, `Seller`, `Admin`).

### 2. Seller Storefront & Inventory
- **2.1**: Associate each seller with a `Shop` record stored in `data/shops.txt`.
- **2.2**: Allow sellers to create new `Product` listings assigned to a `CategoryTree` node and connect them in `productGraph_`.
- **2.3**: Reject any product edit attempt where `product.sellerId != currentUser.id()` (except Admin moderation).

### 3. Product Catalogue, Search & Sorting
- **3.1**: Load hierarchical categories into `CategoryTree` and recursively aggregate direct + descendant product counts (`O(n)`).
- **3.2**: Support product lookup by ID via `HashTable` (`O(1)` average), title prefix search via `binarySearchPrefix` (`O(log n)`), and keyword scan via `linearSearchAll` (`O(n)`).
- **3.3**: Sort `DynamicArray<Product>` using selectable `bubbleSort` (`O(n^2)`), `insertionSort` (`O(n^2)`), or `mergeSort` (`O(n log n)`) with step counters.
- **3.4**: Rotate featured deals using `CircularLinkedList` (`O(1)` cursor advance) and discover related products using `AdjacencyGraph` BFS/DFS (`O(V + E)`).

### 4. Shopping Cart, Stack Undo & Checkout
- **4.1**: Store buyer cart items in `DynamicArray<CartItem>` and reject quantities exceeding `product.stock`.
- **4.2**: Push every cart mutation (`ADD`, `UPDATE`, `REMOVE`) onto both `ArrayStack<CartAction>` and `LinkedStack<CartAction>` (`O(1)`).
- **4.3**: Pop the most recent `CartAction` on Undo and restore the previous quantity.
- **4.4**: Compute subtotal, coupon discount (`DARAZ10`, `FREE50`, `VIP20`), delivery fee, and final total; on checkout, atomically verify and deduct inventory, clear cart, award reward points, and persist `orders.txt` and `products.txt`.

### 5. Order Processing & State Machine
- **5.1**: Enqueue newly placed orders into `CircularArrayQueue<std::string>` (`O(1)`) and notifications into `LinkedQueue<std::string>` (`O(1)`).
- **5.2**: Dequeue the oldest `Placed` order FIFO when processing the seller queue.
- **5.3**: Validate every status transition against `orderStateGraph_` (`AdjacencyGraph`) so invalid state jumps are rejected.

### 6. Fair Reviews & Private Chat
- **6.1**: Allow review submission only when the buyer owns a `Delivered` order containing the product and has not already reviewed that `(orderId, productId)` pair; recalculate `avgRating` and save `reviews.txt`.
- **6.2**: Store conversation messages in `SinglyLinkedList<Message>` (`O(1)` tail append) and enforce participant-only access (`buyerId` or `sellerId`).
- **6.3**: Persist conversations and messages to `data/conversations.txt`.

### 7. Admin Moderation & Persistence
- **7.1**: Allow buyers/sellers to submit reports (`product`, `chat`, `return`) stored in `data/reports.txt`.
- **7.2**: Allow Admin to resolve reports (deactivate listing, block chat, approve refund, dismiss) and record every decision in `data/audit_logs.txt`.
- **7.3**: Reload all 12 files from `data/` on application startup and rebuild all `HashTable`, `CategoryTree`, `AdjacencyGraph`, `CircularLinkedList`, and `CircularArrayQueue` structures.

---

## Features-to-Coding Matrix (Actual Measured File Metrics)
*Measured directly from the compiled C++14 & frontend source files (`non-empty LOC`):*

| Sr # | Feature / Module | DSA Concept Used | Operation Performed | Complexity Analysis | Primary Source Files | Measured Non-Empty LOC |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | Catalogue Search & Indexing | `DynamicArray`, `HashTable`, `SearchingAlgorithms` | Hash lookup, linear & binary search | `O(1)` avg / `O(log n)` / `O(n)` | `dsa/DynamicArray.h`, `dsa/HashTable.h`, `dsa/SearchingAlgorithms.h` | 408 |
| 2 | Product Ranking & Sorting | `SortingAlgorithms` (Bubble, Insertion, Merge) | Compare & swap/merge | `O(n^2)` / `O(n log n)` | `dsa/SortingAlgorithms.h` | 113 |
| 3 | Chat History & Recently Viewed | `SinglyLinkedList`, `DoublyLinkedList`, `CircularLinkedList` | Tail append, LRU front move, circular rotate | `O(1)` append/next; `O(n)` search | `dsa/SinglyLinkedList.h`, `dsa/DoublyLinkedList.h`, `dsa/CircularLinkedList.h` | 350 |
| 4 | Cart Undo History | `ArrayStack`, `LinkedStack` | LIFO push and pop | `O(1)` | `dsa/Stacks.h`, `models/Cart.h` | 200 |
| 5 | Order & Notification Queues | `CircularArrayQueue`, `LinkedQueue` | FIFO enqueue and dequeue | `O(1)` | `dsa/Queues.h` | 163 |
| 6 | Category Browsing | `CategoryTree` + Recursion | Recursive pre-order & subtree count | `O(n)` | `dsa/CategoryTree.h` | 155 |
| 7 | Related Products & Order State Graph | `AdjacencyGraph` (BFS & DFS) | Graph traversal & edge check | `O(V + E)` | `dsa/ProductGraph.h` | 188 |
| 8 | OOP Models, Services, Server & Storage | OOP Inheritance + `FileStorage` + `HttpServer` | File read/write & REST routing | `O(n)` file scan | `models/*.h`, `backend/*.h/.cpp`, `server_main.cpp`, `cli_main.cpp` | 3,861 |
| 9 | Marketplace UI & Viva Panel | HTML5 / CSS3 / Vanilla JS | Presentation & DSA telemetry | — | `frontend/index.html`, `frontend/styles.css`, `frontend/app.js` | 1,480 |
| 10 | Automated Verification | Custom DSA & Policy Assertions | 36 unit + integration checks | — | `tests/test_main.cpp` | 189 |

---

## Suggested Multi-Day GitHub Commit Plan (2 Members)
To satisfy the course GitHub rule (*commits from all members distributed over multiple days*):
1. **Member 2 (Backend/DSA)** — Days 1–3: `dsa/DynamicArray.h`, `dsa/HashTable.h`, `dsa/SinglyLinkedList.h`, `dsa/DoublyLinkedList.h`, `dsa/CircularLinkedList.h`.
2. **Member 1 (Frontend/Integration)** — Days 2–4: `frontend/index.html`, `frontend/styles.css`, wireframes & UI layout.
3. **Member 2 (Backend/DSA)** — Days 5–7: `dsa/Stacks.h`, `dsa/Queues.h`, `dsa/SortingAlgorithms.h`, `dsa/SearchingAlgorithms.h`, `dsa/CategoryTree.h`, `dsa/ProductGraph.h`, `models/*.h`.
4. **Member 2 (Backend/DSA)** — Days 8–10: `backend/FileStorage.*`, `backend/MarketplaceEngine.*`.
5. **Member 1 (Frontend/Integration)** — Days 10–13: `backend/HttpServer.*`, `frontend/app.js`, `cli_main.cpp`, live DSA drawer integration.
6. **Both Members** — Days 14–16: `tests/test_main.cpp`, bug fixes, screenshots, and final `.docx` report.
