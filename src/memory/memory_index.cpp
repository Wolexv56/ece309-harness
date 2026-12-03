// src/memory/memory_index.cpp — YOU IMPLEMENT. Spec §4.3.

#include "memory/memory_index.h"
#include <utility>

MemoryIndex::~MemoryIndex()
{
    clear();
}

bool MemoryIndex::insert(MemoryRecord rec)
{
    Node **current = &root_;

    while (*current != nullptr)
    {
        if (rec.id == (*current)->rec.id)
        {
            return false;
        }

        if (rec.id < (*current)->rec.id)
        {
            current = &((*current)->left);
        }
        else
        {
            current = &((*current)->right);
        }
    }

    *current = new Node{std::move(rec), nullptr, nullptr};
    ++count_;

    return true;
}

const MemoryRecord *MemoryIndex::find(std::uint64_t id) const
{
    const Node *current = root_;

    while (current != nullptr)
    {
        if (id == current->rec.id)
        {
            return &current->rec;
        }

        if (id < current->rec.id)
        {
            current = current->left;
        }
        else
        {
            current = current->right;
        }
    }

    return nullptr;
}

bool MemoryIndex::remove(std::uint64_t id)
{
    Node **current = &root_;

    while (*current != nullptr && (*current)->rec.id != id)
    {
        if (id < (*current)->rec.id)
        {
            current = &((*current)->left);
        }
        else
        {
            current = &((*current)->right);
        }
    }

    if (*current == nullptr)
    {
        return false;
    }

    Node *node = *current;

    if (node->left == nullptr)
    {
        *current = node->right;
        delete node;
    }
    else if (node->right == nullptr)
    {
        *current = node->left;
        delete node;
    }
    else
    {
        Node **successor = &(node->right);

        while ((*successor)->left != nullptr)
        {
            successor = &((*successor)->left);
        }

        Node *temp = *successor;
        node->rec = std::move(temp->rec);
        *successor = temp->right;
        delete temp;
    }

    --count_;
    return true;
}

std::size_t MemoryIndex::size() const noexcept { return count_; }

std::size_t MemoryIndex::height() const
{
    std::function<std::size_t(const Node *)> depth;

    depth = [&](const Node *node) -> std::size_t
    {
        if (node == nullptr)
        {
            return 0;
        }

        std::size_t left = depth(node->left);
        std::size_t right = depth(node->right);

        return 1 + (left > right ? left : right);
    };

    return depth(root_);
}

void MemoryIndex::for_each_in_order(
    const std::function<void(const MemoryRecord &)> &fn) const
{
    std::function<void(const Node *)> visit;

    visit = [&](const Node *node)
    {
        if (node == nullptr)
        {
            return;
        }

        visit(node->left);
        fn(node->rec);
        visit(node->right);
    };

    visit(root_);
}

void MemoryIndex::clear()
{
    std::function<void(Node *)> destroy;

    destroy = [&](Node *node)
    {
        if (node == nullptr)
        {
            return;
        }

        destroy(node->left);
        destroy(node->right);

        delete node;
    };

    destroy(root_);

    root_ = nullptr;
    count_ = 0;
}
