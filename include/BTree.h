#pragma once
#include <vector>
#include <memory>
#include <algorithm>

class BTree {
public:
    struct Record {
        int key;
        void* data;  // Pointer to actual row data
        
        Record(int k, void* d) : key(k), data(d) {}
        ~Record() { /* no-op: data is owned by Table::rows */ }
    };

    BTree(int degree = 2) : degree(degree), root(nullptr) {}
    ~BTree();
    
    void insert(int key, void* data);
    Record* search(int key);
    void remove(int key);

private:
    struct Node {
        bool is_leaf;
        std::vector<int> keys;
        std::vector<std::unique_ptr<Node>> children;
        std::vector<std::unique_ptr<Record>> records;

        Node(bool leaf = false) : is_leaf(leaf) {}
    };

    int degree;
    std::unique_ptr<Node> root;

    private:
    // Helper functions
    void split_child(Node* parent, int index);
    void insert_nonfull(Node* node, int key, void* data);
    Record* search(Node* node, int key);
    void remove(Node* node, int key);  // Add this line
    void remove_from_leaf(Node* node, int idx);
    void remove_from_nonleaf(Node* node, int idx);
    void borrow_from_prev(Node* node, int idx);
    void borrow_from_next(Node* node, int idx);
    void merge(Node* node, int idx);
    void fill(Node* node, int idx);
    int find_key(Node* node, int key);
};
