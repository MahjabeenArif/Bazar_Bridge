# BazaarBridge: A DSA-Powered Multi-Vendor Shopping Marketplace

**Course:** CS-214 — Data Structures & Algorithms (Fall 2026)  
**Institution:** Faculty of Computer Science and Engineering (FCSE), GIK Institute  
**Project Type:** Semester Project with Modular Frontend & Backend Implementation  

## Group Members
* **Mahjabeen Arif** — Reg. No.: 2025366 
* **Ahmed Rehman** — Reg. No.: 2025077

## Overview
**BazaarBridge** is a multi-vendor e-commerce marketplace prototype inspired by Daraz that combines a clean shopping interface with custom-built Data Structures and Algorithms (DSA) in the backend. Buyers can browse, search, filter, and sort products, manage their cart, place orders, chat with sellers, and leave reviews, while sellers manage storefronts/inventory and admins moderate reports and platform policies.

## Project Structure
* `frontend/` — Screens, navigation, product cards, cart view, chat view, and dashboards
* `backend/` — Application services, business rules, and HTTP/file storage logic
* `dsa/` — Custom implementations of Arrays, Linked Lists, Stacks, Queues, Sorting, Searching, Hash Tables, Trees, and Graphs
* `models/` — OOP classes (`User`, `Buyer`, `Seller`, `Admin`, `Product`, `Shop`, `Cart`, `Order`, `Review`, `Message`)
* `data/` — Sample records and persistent storage files
* `tests/` — Test cases for modules and DSA operations
* `docs/` — Diagrams, screenshots, and project report

## DSA Implementations
* **Arrays & Searching:** Product, cart, and order lists with Linear Search $O(n)$ and Binary Search $O(\log n)$
* **Linked Lists:** Singly Linked List for chat/notifications, Doubly Linked List for recently viewed items, and Circular Linked List for featured promotions
* **Stacks & Queues:** Array/Linked Stacks ($O(1)$) for cart undo/navigation; Array/Linked Queues ($O(1)$) for FIFO order and notification processing
* **Sorting & Hash Tables:** Bubble/Insertion Sort $O(n^2)$ and Merge Sort $O(n \log n)$ for catalogue ranking; Hash Tables ($O(1)$ average lookup) for user, product, and order IDs
* **Trees & Graphs:** Recursive Category Tree traversal $O(n)$ and Graph BFS/DFS $O(V + E)$ for related products and order-state transitions

## How to Build & Run
```bash
make
./cli_main