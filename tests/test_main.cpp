#include "../backend/JsonUtil.h"
#include "../backend/MarketplaceEngine.h"
#include "../dsa/CategoryTree.h"
#include "../dsa/CircularLinkedList.h"
#include "../dsa/DoublyLinkedList.h"
#include "../dsa/DynamicArray.h"
#include "../dsa/HashTable.h"
#include "../dsa/ProductGraph.h"
#include "../dsa/Queues.h"
#include "../dsa/SearchingAlgorithms.h"
#include "../dsa/SinglyLinkedList.h"
#include "../dsa/SortingAlgorithms.h"
#include "../dsa/Stacks.h"

#include <cassert>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace bb::dsa;
using namespace bb::backend;

namespace {

int testsPassed = 0;

void check(bool cond, const std::string& name) {
    if (!cond) {
        std::cerr << "[FAIL] " << name << "\n";
        std::exit(1);
    }
    ++testsPassed;
}

std::string extractToken(const ApiResult& r) {
    HashTable<std::string> map(17);
    parseFlatJsonObject(r.dataJson, map);
    return getJsonField(map, "token");
}

void testCustomDsaStructures() {
    // 1. DynamicArray
    DynamicArray<int> arr(2);
    arr.pushBack(10);
    arr.pushBack(20);
    arr.pushBack(30);
    arr.insertAt(1, 15);
    check(arr.size() == 4 && arr[1] == 15 && arr[3] == 30, "DynamicArray pushBack/insertAt");
    arr.removeAt(1);
    check(arr.size() == 3 && arr[1] == 20, "DynamicArray removeAt");

    // 2. SinglyLinkedList
    SinglyLinkedList<std::string> sll;
    sll.append("m1");
    sll.append("m2");
    sll.prepend("m0");
    check(sll.size() == 3 && sll.head()->data == "m0" && sll.tail()->data == "m2", "SinglyLinkedList head/tail");
    check(sll.removeFirst("m1") && sll.size() == 2, "SinglyLinkedList removeFirst");

    // 3. DoublyLinkedList (LRU recently viewed)
    DoublyLinkedList<std::string> dll;
    dll.pushUniqueFront("PRD-1", 3);
    dll.pushUniqueFront("PRD-2", 3);
    dll.pushUniqueFront("PRD-3", 3);
    dll.pushUniqueFront("PRD-1", 3); // moves PRD-1 to front
    check(dll.size() == 3 && dll.head()->data == "PRD-1" && dll.tail()->data == "PRD-2", "DoublyLinkedList pushUniqueFront");

    // 4. CircularLinkedList
    CircularLinkedList<int> cll;
    cll.append(1);
    cll.append(2);
    cll.append(3);
    check(cll.currentAndAdvance() == 1 && cll.currentAndAdvance() == 2 &&
          cll.currentAndAdvance() == 3 && cll.currentAndAdvance() == 1, "CircularLinkedList rotation");

    // 5. ArrayStack & LinkedStack (LIFO)
    ArrayStack<int> aStack;
    LinkedStack<int> lStack;
    aStack.push(100); aStack.push(200);
    lStack.push(100); lStack.push(200);
    check(aStack.pop() == 200 && aStack.pop() == 100 && aStack.empty(), "ArrayStack LIFO");
    check(lStack.pop() == 200 && lStack.pop() == 100 && lStack.empty(), "LinkedStack LIFO");

    // 6. CircularArrayQueue & LinkedQueue (FIFO)
    CircularArrayQueue<int> caQueue(2);
    LinkedQueue<int> lQueue;
    caQueue.enqueue(1); caQueue.enqueue(2); caQueue.enqueue(3); // triggers resize
    lQueue.enqueue(1); lQueue.enqueue(2); lQueue.enqueue(3);
    check(caQueue.dequeue() == 1 && caQueue.dequeue() == 2 && caQueue.dequeue() == 3, "CircularArrayQueue FIFO");
    check(lQueue.dequeue() == 1 && lQueue.dequeue() == 2 && lQueue.dequeue() == 3, "LinkedQueue FIFO");

    // 7. HashTable collision handling & rehashing
    HashTable<int> ht(7);
    for (int i = 0; i < 40; ++i) {
        ht.put("KEY-" + std::to_string(i), i * 10);
    }
    check(ht.size() == 40, "HashTable insert & rehash");
    int* found = ht.find("KEY-27");
    check(found && *found == 270, "HashTable lookup after rehash");
    check(ht.remove("KEY-27") && !ht.contains("KEY-27"), "HashTable remove");

    // 8. Sorting & Searching
    DynamicArray<int> nums;
    int raw[] = {42, 7, 19, 3, 25, 11};
    for (int i = 0; i < 6; ++i) nums.pushBack(raw[i]);
    auto asc = [](int a, int b) { return a < b; };

    DynamicArray<int> bArr = nums;
    bubbleSort(bArr, asc);
    DynamicArray<int> iArr = nums;
    insertionSort(iArr, asc);
    DynamicArray<int> mArr = nums;
    mergeSort(mArr, asc);
    check(bArr[0] == 3 && bArr[5] == 42, "BubbleSort ascending");
    check(iArr[0] == 3 && iArr[5] == 42, "InsertionSort ascending");
    check(mArr[0] == 3 && mArr[5] == 42, "MergeSort ascending");

    int idxHit = binarySearchExact(mArr, 19, [](int v) { return v; });
    int idxMiss = binarySearchExact(mArr, 999, [](int v) { return v; });
    check(idxHit == 3 && idxMiss == -1, "BinarySearch exact & miss");

    // 9. CategoryTree recursion
    CategoryTree tree;
    tree.addCategory("C1", "Electronics", "CAT-ROOT");
    tree.addCategory("C2", "Audio", "C1");
    tree.incrementDirectCount("C1");
    tree.incrementDirectCount("C2");
    tree.incrementDirectCount("C2");
    check(tree.countProductsInSubtree("C1") == 3, "CategoryTree recursive count");

    // 10. AdjacencyGraph BFS & DFS
    AdjacencyGraph g;
    g.addUndirectedEdge("A", "B");
    g.addUndirectedEdge("A", "C");
    g.addUndirectedEdge("B", "D");
    auto bfs = g.bfs("A", 5);
    auto dfs = g.dfs("A", 5);
    check(bfs.size() == 3 && dfs.size() == 3, "AdjacencyGraph BFS & DFS");
}

void testMarketplaceChecklist() {
    // Use an isolated test data directory
    std::system("if exist data_test rmdir /s /q data_test");
    std::system("mkdir data_test");

    MarketplaceEngine engine("data_test");
    engine.initialize(true);

    // 1. Account roles & login
    ApiResult bLogin = engine.login("buyer@bazaar.pk", "buyer123");
    ApiResult sLogin = engine.login("seller@bazaar.pk", "seller123");
    ApiResult s2Login = engine.login("zara@bazaar.pk", "zara123");
    ApiResult aLogin = engine.login("admin@bazaar.pk", "admin123");
    check(bLogin.ok && sLogin.ok && s2Login.ok && aLogin.ok, "Demo role logins");

    std::string buyerTok = extractToken(bLogin);
    std::string sellerTok = extractToken(sLogin);
    std::string seller2Tok = extractToken(s2Login);
    std::string adminTok = extractToken(aLogin);

    // Role enforcement: buyer cannot create product or access admin
    check(!engine.createProduct(buyerTok, "CAT-AUDIO", "Hack", "desc", "New", 100, 0, 5, false).ok,
          "Buyer blocked from seller product creation");
    check(!engine.getAdminDashboard(sellerTok).ok, "Seller blocked from admin dashboard");

    // 2. Product ownership: Zara cannot edit Hamza's PRD-101
    check(!engine.updateProduct(seller2Tok, "PRD-101", "Hijack", "", 10, 0, 1, true).ok,
          "Product ownership enforced across sellers");

    // 3. Cart & stock + Stack Undo
    check(!engine.addToCart(buyerTok, "PRD-101", 9999).ok, "Reject quantity exceeding stock");
    check(engine.addToCart(buyerTok, "PRD-102", 2).ok, "Add 2 units to cart");
    check(engine.undoCartAction(buyerTok).ok, "Undo cart action via Stack");
    // Re-add 1 unit of PRD-102 (11800 with 5% discount = 11210)
    check(engine.addToCart(buyerTok, "PRD-102", 1).ok, "Re-add 1 unit to cart");

    // 4. Pricing & coupon checkout
    ApiResult chk = engine.checkout(buyerTok, "GIKI Hostel 5", "DARAZ10");
    check(chk.ok, "Checkout succeeds with DARAZ10 coupon");

    // 5. FIFO Queue processing & Graph order-state validation
    ApiResult proc = engine.processNextOrderInQueue(seller2Tok);
    // ORD-1002 is Zara's Placed order at front of FIFO queue
    check(proc.ok, "FIFO queue processes Zara's Placed order");
    check(!engine.updateOrderStatus(seller2Tok, "ORD-1002", "Delivered").ok,
          "OrderStateGraph blocks skipping Confirmed -> Delivered");
    check(engine.updateOrderStatus(seller2Tok, "ORD-1002", "Packed").ok,
          "OrderStateGraph allows Confirmed -> Packed");

    // 6. Chat privacy & Fair reviews
    ApiResult chatsSeller2 = engine.getConversations(seller2Tok);
    // CONV-1 is between buyer1 and seller1, so Zara should not see it
    check(chatsSeller2.dataJson.find("CONV-1") == std::string::npos, "Chat privacy enforced");

    // Duplicate review on ORD-1001 / PRD-101 blocked
    check(!engine.submitReview(buyerTok, "ORD-1001", "PRD-101", 5, "Duplicate").ok,
          "Duplicate review prevented for same order item");
    // Review on un-delivered order blocked
    check(!engine.submitReview(buyerTok, "ORD-1002", "PRD-106", 5, "Too early").ok,
          "Un-delivered order cannot be reviewed");

    // 7. Persistence across reload
    ApiResult newProd = engine.createProduct(sellerTok, "CAT-PERIPH", "Test Mechanical NumPad",
                                             "Compact numpad", "New", 3500, 0, 8, false);
    check(newProd.ok, "Create product before reload");

    MarketplaceEngine reloaded("data_test");
    reloaded.initialize(false);
    ApiResult searchAfter = reloaded.getCatalogue("Test Mechanical NumPad", "linear", "", "price", "asc", "merge");
    check(searchAfter.ok && searchAfter.dataJson.find("Test Mechanical NumPad") != std::string::npos,
          "Persisted product survives disk reload");

    std::system("if exist data_test rmdir /s /q data_test");
}

} // namespace

int main() {
    testCustomDsaStructures();
    testMarketplaceChecklist();
    std::cout << "All " << testsPassed << " BazaarBridge DSA & marketplace tests PASSED!\n";
    return 0;
}
