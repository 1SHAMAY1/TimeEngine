#pragma once
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEPlumbing.hpp"
#include <unordered_set>
#include <utility>
#include <functional>

// ==========================================
// TESet - Engine Hash Set Template
// ==========================================
template <typename KeyType, typename Hasher = TEHash<KeyType>> class TESet
{
private:
    std::unordered_set<KeyType, Hasher> m_Set;

public:
    using key_type = KeyType;
    using value_type = KeyType;
    using size_type = size_t;
    using difference_type = ptrdiff_t;
    using hasher = Hasher;
    using reference = value_type &;
    using const_reference = const value_type &;
    using iterator = typename std::unordered_set<KeyType, Hasher>::iterator;
    using const_iterator = typename std::unordered_set<KeyType, Hasher>::const_iterator;

    TESet() = default;
    TESet(std::initializer_list<KeyType> initList) : m_Set(initList) {}

    size_t Num() const { return m_Set.size(); }
    size_t Size() const { return m_Set.size(); }
    size_t size() const { return m_Set.size(); }
    bool IsEmpty() const { return m_Set.empty(); }
    bool empty() const { return m_Set.empty(); }

    void Add(const KeyType &key) { m_Set.insert(key); }
    void Add(KeyType &&key) { m_Set.insert(TEMove(key)); }
    void insert(const KeyType &key) { m_Set.insert(key); }
    void insert(KeyType &&key) { m_Set.insert(TEMove(key)); }

    bool Contains(const KeyType &key) const { return m_Set.find(key) != m_Set.end(); }
    size_t count(const KeyType &key) const { return m_Set.count(key); }
    iterator find(const KeyType &key) { return m_Set.find(key); }
    const_iterator find(const KeyType &key) const { return m_Set.find(key); }

    bool Remove(const KeyType &key) { return m_Set.erase(key) > 0; }
    size_t erase(const KeyType &key) { return m_Set.erase(key); }
    iterator erase(const_iterator pos) { return m_Set.erase(pos); }
    iterator erase(const_iterator first, const_iterator last) { return m_Set.erase(first, last); }

    void Empty() { m_Set.clear(); }
    void Clear() { m_Set.clear(); }
    void clear() { m_Set.clear(); }

    bool operator==(const TESet &other) const { return m_Set == other.m_Set; }
    bool operator!=(const TESet &other) const { return m_Set != other.m_Set; }

    iterator begin() { return m_Set.begin(); }
    iterator end() { return m_Set.end(); }
    const_iterator begin() const { return m_Set.begin(); }
    const_iterator end() const { return m_Set.end(); }
    const_iterator cbegin() const { return m_Set.cbegin(); }
    const_iterator cend() const { return m_Set.cend(); }
};
