#ifndef BAZAARBRIDGE_PRODUCT_GRAPH_H
#define BAZAARBRIDGE_PRODUCT_GRAPH_H

#include "DynamicArray.h"
#include "HashTable.h"
#include "Queues.h"
#include "SinglyLinkedList.h"
#include "Stacks.h"
#include <string>

namespace bb {
namespace dsa {

struct GraphEdge {
    std::string targetId;
    std::string relation;
};

struct GraphVertex {
    std::string id;
    SinglyLinkedList<GraphEdge> neighbors;
};

/**
 * Undirected/Directed Adjacency-List Graph supporting BFS and DFS traversals.
 * Used both for Related Product recommendations and Valid Order-State Transitions.
 * Time Complexity: O(V + E).
 */
class AdjacencyGraph {
private:
    DynamicArray<GraphVertex*> vertices_;
    HashTable<int> indexById_;

    int ensureVertex(const std::string& id) {
        int* existing = indexById_.find(id);
        if (existing) return *existing;
        int idx = vertices_.size();
        GraphVertex* v = new GraphVertex();
        v->id = id;
        vertices_.pushBack(v);
        indexById_.put(id, idx);
        return idx;
    }

public:
    AdjacencyGraph() : indexById_(61) {}

    ~AdjacencyGraph() {
        clear();
    }

    AdjacencyGraph(const AdjacencyGraph&) = delete;
    AdjacencyGraph& operator=(const AdjacencyGraph&) = delete;

    void clear() {
        for (int i = 0; i < vertices_.size(); ++i) {
            delete vertices_[i];
        }
        vertices_.clear();
        indexById_.clear();
    }

    void addVertex(const std::string& id) {
        ensureVertex(id);
    }

    void addDirectedEdge(const std::string& from, const std::string& to, const std::string& relation = "next") {
        int u = ensureVertex(from);
        ensureVertex(to);
        // Prevent duplicate edge
        bool exists = false;
        vertices_[u]->neighbors.traverse([&](const GraphEdge& e) {
            if (e.targetId == to) exists = true;
        });
        if (!exists) {
            GraphEdge edge;
            edge.targetId = to;
            edge.relation = relation;
            vertices_[u]->neighbors.append(edge);
        }
    }

    void addUndirectedEdge(const std::string& a, const std::string& b, const std::string& relation = "related") {
        if (a == b) return;
        addDirectedEdge(a, b, relation);
        addDirectedEdge(b, a, relation);
    }

    bool hasDirectedEdge(const std::string& from, const std::string& to, int* stepsOut = nullptr) const {
        int steps = 1;
        int* idxPtr = indexById_.find(from);
        if (!idxPtr) {
            if (stepsOut) *stepsOut = steps;
            return false;
        }
        bool found = false;
        vertices_[*idxPtr]->neighbors.traverse([&](const GraphEdge& e) {
            ++steps;
            if (e.targetId == to) found = true;
        });
        if (stepsOut) *stepsOut = steps;
        return found;
    }

    /**
     * Breadth-First Search from startId, returning discovered IDs (excluding startId) up to limit.
     * Uses custom LinkedQueue. Complexity: O(V + E).
     */
    DynamicArray<std::string> bfs(const std::string& startId, int limit = 6, int* stepsOut = nullptr) const {
        DynamicArray<std::string> result;
        int steps = 0;
        int* startIdxPtr = indexById_.find(startId);
        if (!startIdxPtr) {
            if (stepsOut) *stepsOut = 1;
            return result;
        }

        DynamicArray<bool> visited(vertices_.size());
        for (int i = 0; i < vertices_.size(); ++i) visited.pushBack(false);

        LinkedQueue<int> queue;
        visited[*startIdxPtr] = true;
        queue.enqueue(*startIdxPtr);

        while (!queue.empty() && result.size() < limit) {
            int u = queue.dequeue();
            ++steps;
            if (u != *startIdxPtr) {
                result.pushBack(vertices_[u]->id);
                if (result.size() >= limit) break;
            }
            vertices_[u]->neighbors.traverse([&](const GraphEdge& edge) {
                ++steps;
                int* vIdxPtr = indexById_.find(edge.targetId);
                if (vIdxPtr && !visited[*vIdxPtr]) {
                    visited[*vIdxPtr] = true;
                    queue.enqueue(*vIdxPtr);
                }
            });
        }
        if (stepsOut) *stepsOut = steps;
        return result;
    }

    /**
     * Depth-First Search from startId using custom LinkedStack. Complexity: O(V + E).
     */
    DynamicArray<std::string> dfs(const std::string& startId, int limit = 6, int* stepsOut = nullptr) const {
        DynamicArray<std::string> result;
        int steps = 0;
        int* startIdxPtr = indexById_.find(startId);
        if (!startIdxPtr) {
            if (stepsOut) *stepsOut = 1;
            return result;
        }

        DynamicArray<bool> visited(vertices_.size());
        for (int i = 0; i < vertices_.size(); ++i) visited.pushBack(false);

        LinkedStack<int> stack;
        stack.push(*startIdxPtr);

        while (!stack.empty() && result.size() < limit) {
            int u = stack.pop();
            ++steps;
            if (visited[u]) continue;
            visited[u] = true;
            if (u != *startIdxPtr) {
                result.pushBack(vertices_[u]->id);
                if (result.size() >= limit) break;
            }
            vertices_[u]->neighbors.traverse([&](const GraphEdge& edge) {
                ++steps;
                int* vIdxPtr = indexById_.find(edge.targetId);
                if (vIdxPtr && !visited[*vIdxPtr]) {
                    stack.push(*vIdxPtr);
                }
            });
        }
        if (stepsOut) *stepsOut = steps;
        return result;
    }

    DynamicArray<std::string> neighborsOf(const std::string& id) const {
        DynamicArray<std::string> out;
        int* idxPtr = indexById_.find(id);
        if (!idxPtr) return out;
        vertices_[*idxPtr]->neighbors.traverse([&](const GraphEdge& edge) {
            out.pushBack(edge.targetId);
        });
        return out;
    }

    DynamicArray<std::string> allVertexIds() const {
        DynamicArray<std::string> out(vertices_.size() > 0 ? vertices_.size() : 8);
        for (int i = 0; i < vertices_.size(); ++i) {
            out.pushBack(vertices_[i]->id);
        }
        return out;
    }

    int vertexCount() const { return vertices_.size(); }

    int edgeCount() const {
        int total = 0;
        for (int i = 0; i < vertices_.size(); ++i) {
            total += vertices_[i]->neighbors.size();
        }
        return total;
    }
};

} // namespace dsa
} // namespace bb

#endif // BAZAARBRIDGE_PRODUCT_GRAPH_H
