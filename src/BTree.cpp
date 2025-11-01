#include "BTree.h"
#include <iostream>

BTree::~BTree() {
    // Smart pointers will handle cleanup
}

void BTree::insert(int key, void* data) {
    if (!root) {
        root = std::make_unique<Node>(true);
        root->keys.push_back(key);
        root->records.push_back(std::make_unique<Record>(key, data));
        return;
    }
    
    if (root->keys.size() == 2 * degree - 1) {
        auto new_root = std::make_unique<Node>(false);
        new_root->children.push_back(std::move(root));
        root = std::move(new_root);
        split_child(root.get(), 0);
    }
    
    insert_nonfull(root.get(), key, data);
}

void BTree::insert_nonfull(Node* node, int key, void* data) {
    int i = node->keys.size() - 1;
    
    if (node->is_leaf) {
        node->keys.insert(std::upper_bound(node->keys.begin(), node->keys.end(), key), key);
        auto it = std::lower_bound(node->keys.begin(), node->keys.end(), key);
        int pos = it - node->keys.begin();
        node->records.insert(node->records.begin() + pos, std::make_unique<Record>(key, data));
    } else {
        while (i >= 0 && key < node->keys[i]) i--;
        i++;
        
        if (node->children[i]->keys.size() == 2 * degree - 1) {
            split_child(node, i);
            if (key > node->keys[i]) i++;
        }
        
        insert_nonfull(node->children[i].get(), key, data);
    }
}

void BTree::split_child(Node* parent, int index) {
    Node* child = parent->children[index].get();
    auto new_node = std::make_unique<Node>(child->is_leaf);
    
    // Move the right half of child to new_node
    new_node->keys.assign(child->keys.begin() + degree, child->keys.end());
    child->keys.erase(child->keys.begin() + degree - 1, child->keys.end());
    
    if (!child->is_leaf) {
        new_node->children.assign(
            std::make_move_iterator(child->children.begin() + degree),
            std::make_move_iterator(child->children.end()));
        child->children.erase(child->children.begin() + degree, child->children.end());
    } else {
        new_node->records.assign(
            std::make_move_iterator(child->records.begin() + degree),
            std::make_move_iterator(child->records.end()));
        child->records.erase(child->records.begin() + degree, child->records.end());
    }
    
    // Insert the middle key of child into parent
    parent->keys.insert(parent->keys.begin() + index, child->keys.back());
    child->keys.pop_back();
    
    // Insert new_node as a child of parent
    parent->children.insert(parent->children.begin() + index + 1, std::move(new_node));
}

BTree::Record* BTree::search(int key) {
    return search(root.get(), key);
}

BTree::Record* BTree::search(Node* node, int key) {
    if (!node) return nullptr;
    
    auto it = std::lower_bound(node->keys.begin(), node->keys.end(), key);
    int idx = it - node->keys.begin();
    
    if (idx < node->keys.size() && node->keys[idx] == key) {
        return node->is_leaf ? node->records[idx].get() : nullptr;
    }
    
    if (node->is_leaf) return nullptr;
    
    return search(node->children[idx].get(), key);
}

void BTree::remove(int key) {
    if (!root) return;
    
    remove(root.get(), key);
    
    if (root->keys.empty() && !root->is_leaf) {
        root = std::move(root->children[0]);
    }
}

int BTree::find_key(Node* node, int key) {
    auto it = std::lower_bound(node->keys.begin(), node->keys.end(), key);
    return it - node->keys.begin();
}

void BTree::remove_from_leaf(Node* node, int idx) {
    node->keys.erase(node->keys.begin() + idx);
    node->records.erase(node->records.begin() + idx);
}

void BTree::remove_from_nonleaf(Node* node, int idx) {
    int key = node->keys[idx];
    
    if (node->children[idx]->keys.size() >= degree) {
        Node* pred_node = node->children[idx].get();
        while (!pred_node->is_leaf) {
            pred_node = pred_node->children.back().get();
        }
        int predecessor = pred_node->keys.back();
        node->keys[idx] = predecessor;
        remove(node->children[idx].get(), predecessor);
    } else if (node->children[idx+1]->keys.size() >= degree) {
        Node* succ_node = node->children[idx+1].get();
        while (!succ_node->is_leaf) {
            succ_node = succ_node->children.front().get();
        }
        int successor = succ_node->keys.front();
        node->keys[idx] = successor;
        remove(node->children[idx+1].get(), successor);
    } else {
        merge(node, idx);
        remove(node->children[idx].get(), key);
    }
}

void BTree::merge(Node* node, int idx) {
    Node* child = node->children[idx].get();
    Node* sibling = node->children[idx+1].get();
    
    child->keys.push_back(node->keys[idx]);
    child->keys.insert(child->keys.end(), sibling->keys.begin(), sibling->keys.end());
    
    if (!child->is_leaf) {
        child->children.insert(child->children.end(), 
            std::make_move_iterator(sibling->children.begin()),
            std::make_move_iterator(sibling->children.end()));
    } else {
        child->records.insert(child->records.end(),
            std::make_move_iterator(sibling->records.begin()),
            std::make_move_iterator(sibling->records.end()));
    }
    
    node->keys.erase(node->keys.begin() + idx);
    node->children.erase(node->children.begin() + idx + 1);
}

void BTree::fill(Node* node, int idx) {
    if (idx != 0 && node->children[idx-1]->keys.size() >= degree) {
        borrow_from_prev(node, idx);
    } else if (idx != node->keys.size() && node->children[idx+1]->keys.size() >= degree) {
        borrow_from_next(node, idx);
    } else {
        if (idx != node->keys.size())
            merge(node, idx);
        else
            merge(node, idx-1);
    }
}

void BTree::borrow_from_prev(Node* node, int idx) {
    Node* child = node->children[idx].get();
    Node* sibling = node->children[idx-1].get();
    
    child->keys.insert(child->keys.begin(), node->keys[idx-1]);
    node->keys[idx-1] = sibling->keys.back();
    sibling->keys.pop_back();
    
    if (!child->is_leaf) {
        child->children.insert(child->children.begin(), 
            std::move(sibling->children.back()));
        sibling->children.pop_back();
    } else {
        child->records.insert(child->records.begin(),
            std::move(sibling->records.back()));
        sibling->records.pop_back();
    }
}

void BTree::borrow_from_next(Node* node, int idx) {
    Node* child = node->children[idx].get();
    Node* sibling = node->children[idx+1].get();
    
    child->keys.push_back(node->keys[idx]);
    node->keys[idx] = sibling->keys.front();
    sibling->keys.erase(sibling->keys.begin());
    
    if (!child->is_leaf) {
        child->children.push_back(std::move(sibling->children.front()));
        sibling->children.erase(sibling->children.begin());
    } else {
        child->records.push_back(std::move(sibling->records.front()));
        sibling->records.erase(sibling->records.begin());
    }
}

void BTree::remove(Node* node, int key) {
    int idx = find_key(node, key);
    
    if (idx < node->keys.size() && node->keys[idx] == key) {
        if (node->is_leaf) {
            remove_from_leaf(node, idx);
        } else {
            remove_from_nonleaf(node, idx);
        }
    } else {
        if (node->is_leaf) return;
        
        bool flag = (idx == node->keys.size());
        
        if (node->children[idx]->keys.size() < degree) {
            fill(node, idx);
        }
        
        if (flag && idx > node->keys.size()) {
            remove(node->children[idx-1].get(), key);
        } else {
            remove(node->children[idx].get(), key);
        }
    }
}