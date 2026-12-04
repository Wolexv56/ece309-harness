# Final Project Design Log

**Author:** Oyewole Popoola  
**P2 code used:** Mine 
**P3 code used:** Mine and what Dr. Zhou gave us  
**Tools used:** ChatGPT helped with explaining code and concepts, Linux terminal commands, debugging, improving designs,tables and graphs, and fixing grammatical errors. VS Code and GitHub Desktop were used for development and version control in order to add comments.

## 1. LRU cache: why get and put are O(1)

The LRU cache used a hash map and a doubly linked list. The map allows direct access to nodes, while the linked list keeps track of recently used items.

When get() accesses a middle node, the previous node's next pointer is updated to the following node. The following node's previous pointer is updated to the previous node. The accessed node's previous pointer becomes null, and its next pointer points to the current head. The old head's previous pointer points to the accessed node, and the head is updated.

When put() causes an eviction, the tail's previous node becomes the new tail, and its next pointer becomes null. If there is no previous node, both head and tail become null. The removed node is erased from the map and deleted. The new node's previous pointer is set to null, its next pointer points to the old head, and the old head's previous pointer is updated. The head becomes the new node, and the tail is also updated if the list was empty.

Both operations require a constant number of pointer changes and average O(1) hash map operations.

## 2. Heap and top_k

The top_k function uses a min heap to keep track of the k largest elements instead of sorting every element. Since the heap holds at most k elements, insertion and removal take O(log k). Processing n elements takes O(n log k) for k greater than one.

The test used 100,000 randomly made numbers with k = 10.

| Method | Time |
|---|---:|
| Top-k | 4.374 ms |
| Full sort | 40.5745 ms |

Top-k was approximately 9.28 times faster than sorting the entire collection. This makes the heap more efficient when only a small number of results are needed.

## 3. BST height

The BST was tested using IDs 1 through 1,000 inserted sequentially and in shuffled order.

| Insertion order | Height |
|---|---:|
| Sequential | 1,000 |
| Shuffled | 21 |

Sequential insertion causes every new node to become the right child of the previous node. This makes the tree behave like a linked list, causing find() to have a worst-case time complexity of O(n).

Shuffling distributes the nodes across different branches but does not guarantee balance. Using an AVL tree or red-black tree would maintain balance and guarantee O(log n) search performance.

## 4. Three colors in DFS

The three colors represent different states during depth-first search. White means a node has not been visited, gray means it is currently being explored, and black means it has been fully processed.

Consider a graph where A requires B and C, and both B and C require D. After exploring D through B, D becomes black. When D is reached again through C, it should not be considered a cycle.

A visited/not-visited approach that treats every repeated visit as a cycle would incorrectly report one. Separating gray and black nodes prevents this because only revisiting a gray node indicates a cycle.

## 5. Inverted index vs. linear scan

The inverted index stores words alongside their associated document IDs. This avoids searching every document individually.

| Documents | Index (ms/query) | Linear (ms/query) |
|---|---:|---:|
| 100 | 0.0110728 | 0.386957 |
| 1,000 | 0.0465254 | 3.56487 |
| 5,000 | 0.164212 | 18.4996 |

The results show that both search times increase as the number of documents increases. However, linear search increases much faster. At 5,000 documents, indexed search was approximately 113 times faster for the tested query.

The index requires additional memory for posting lists, but this is a reasonable tradeoff for faster repeated searches.

## 6. Threat model

The default policy chain uses an allowlist, argument restrictions, confirmation requirements, and rate limiting. These policies help prevent unauthorized commands, common command injection attempts, and excessive requests. However, allowed programs such as python3 can potentially perform operations that argument restrictions cannot detect. The command execution is simulated, so these policies should not be considered a complete security sandbox.

## 7. What I would design differently

I would replace the regular BST with a self-balancing tree. The difference between heights of 1,000 and 21 shows how much insertion order affects performance. A balanced tree would provide more consistent search times, although it would require additional implementation complexity.

All 27 final tests and four CTest suites passed on NC State's Linux server with strict compiler warnings enabled. Sanitizers were disabled because of the server's virtual memory restrictions, so sanitizer verification remains incomplete.