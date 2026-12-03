# Final Project Design Log
**Author:** Christian Barron-Anaya · **P2 code used:** my own · **P3 code used:** my own
**Tools used:** cppreference.com (syntax and usage of STL functions)

## 1. LRU cache: why get and put are O(1)
**Pointers updated for get() hit on middle node `X`:**
List: `H P X N T`
Unlink: `P->next = N`, `N->prev = P`
Push `X` to front: `X->next = H`, `X->prev = nullptr`, `H->prev = X`, `head_ = X`
New list: `X H P N T`

**Pointers updated for put() that evicts `T`:**
List: `H P X N T`, insert `K` when list is full:
unlink: `tail_ = T->prev;`, `T->next = nullptr`
delete and count eviction: `map_.erase(T->key)` `delete T`  `++evictions`
insert new node: `node = new Node{K, V}`  `node->next = head_`  `head_->prev = node`  `head_ = node`
`map_[K] = node`
New list: `K H P X N`

On the get() operation, there are always 6 pointer operations, no matter how long the list is. 
On the put() operation, the number of pointer operations also does not vary with size.
The node insertion for put() is executed in O(1) time, as it is stored in a hash table,
so the overall execution time of both get() and put() is O(1).

## 2. Heap and top_k
The top_k sort is O(n log k), because it only keeps up to k items in its internal 
MinHeap. For each item in the vector, it only gets added to the MinHeap if it is "worse"
(according to the Less functor) than the top, which takes O(log k) for the MinHeap in 
the worst case. Over all n items, the total cost of the operation is O(n log k).

The table below shows the times to sort 100000 items with top_k (where k = 10), and 
a full sort using `std::sort`. A full sort orders all 100000 items, where a sort with
top_k only cares about the top 10 (as it was accounted for in adding them to the MinHeap).

| sorting method (100000 items) | time (ms) |
|-------------------------------|-----------|
| top_k                         | 0.0052347 |
| std::sort                     | 0.0228728 |

In this case, `std::sort` took 4 times longer to sort all 100000 items.

## 3. BST height
If the items in the BST are inserted in ascending, each item will be placed at the 
end of the rightmost branch according to the BST algorithm, as it is greater than
every element. If this keeps happening, the BST degrades into a linked-list. If the items
are inserted at random, inserted items will be greater than some nodes but not all,
being placed somewhere towards the middle of the tree. This makes the BST much shorter
and more efficient.

The solution is to convert the BST into a self-balancing AVL tree that rearranges the 
elements if it is too lopsided. The table below shows the height of the BST after adding
1000 items in order, and after adding them randomly shuffled.

| order inserted | height |
|----------------|--------|
| in order       | 1000   |
| random         | 20     |

## 4. Three colors in DFS
Three colors (white, gray, black) are needed when doing DFS in a graph, as with just two
colors (visited and not visited), a cycle that is not there may be reported.

For example, in a diamond (a->b, a->c, b->d, c->d), DFS reaches d twice. 
Using a visited/not-visited tracking method would result in an incorrectly reported
cycle, as it has no differentiation between nodes that were visited (gray) and nodes that
are finished processing (black), which d is. An edge to a black node should not indicate
a cycle, but an edge to a gray node does.

## 5. Inverted index vs. linear scan
<!-- Your timing table at 100 / 1,000 / 5,000 documents, and what the trend
     shows. -->
The table below shows the time it takes to search for a two-word query over 100, 1000,
and 5000 randomly-generated documents, using both the skill index search, and a linear
search through the entire document.

| documents | index (ms/query) | linear (ms/query) |
|-----------|------------------|-------------------|
| 100       | 0.00023081       | 0.015686          |
| 1,000     | 0.00114003       | 0.138658          |
| 5,000     | 0.00559126       | 0.703228          |

The skill index search is much faster at ranking documents than the linear search, in
the 5,000 document case, it is over 125 times faster than linear search. 

## 6. Threat model
<!-- 3–5 sentences: what does the default policy chain defend against, and
     what does it NOT? (Hint: python3 is on the allowlist.) -->
The default policy chain blocks any privileged commands (by excluding `sudo`). It also 
blocks command concatenation (using `;`), should the model use it to bypass the allowlist
by running a program as an "argument", and output manipulators using `|`. It also blocks
the highly-dangerous `rm -rf` command, which deletes files and folders without asking for
confirmation first. However, the model can bypass the restrictions in the shell/CLI 
interface by instead running any number of commands in Python, as `python3` is in the 
allowlist.

## 7. What I would design differently
I would give more time to implement a self-balacing AVL tree instead of a standard BST
for improved performance.