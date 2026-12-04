"""Queue (circular array), Stack (dynamic array) and Doubly Linked List."""


class Queue:
    """FIFO queue on a circular array; grows by doubling. O(1) enqueue/dequeue."""

    def __init__(self, capacity=8):
        self._a = [None] * capacity
        self._head = 0
        self._size = 0

    def enqueue(self, item):
        if self._size == len(self._a):
            old, n = self._a, len(self._a)
            self._a = [old[(self._head + i) % n] for i in range(n)] + [None] * n
            self._head = 0
        self._a[(self._head + self._size) % len(self._a)] = item
        self._size += 1

    def dequeue(self):
        if self._size == 0:
            return None
        item = self._a[self._head]
        self._a[self._head] = None
        self._head = (self._head + 1) % len(self._a)
        self._size -= 1
        return item

    def peek(self):
        return self._a[self._head] if self._size else None

    def to_list(self):
        return [self._a[(self._head + i) % len(self._a)] for i in range(self._size)]

    def state(self):
        return {"capacity": len(self._a), "head": self._head,
                "tail": (self._head + self._size) % len(self._a), "size": self._size}

    def __len__(self):
        return self._size


class Stack:
    """LIFO stack on a dynamic array. O(1) push/pop."""

    def __init__(self, limit=None):
        self._a = []
        self._limit = limit

    def push(self, item):
        self._a.append(item)
        if self._limit and len(self._a) > self._limit:
            self._a.pop(0)

    def pop(self):
        return self._a.pop() if self._a else None

    def peek(self):
        return self._a[-1] if self._a else None

    def to_list(self):
        return list(reversed(self._a))  # top first

    def __len__(self):
        return len(self._a)


class _DNode:
    __slots__ = ("data", "prev", "next")

    def __init__(self, data):
        self.data = data
        self.prev = None
        self.next = None


class DoublyLinkedList:
    """Ticket status timeline. O(1) append with head and tail pointers."""

    def __init__(self):
        self.head = None
        self.tail = None
        self._size = 0

    def append(self, data):
        node = _DNode(data)
        if self.tail is None:
            self.head = self.tail = node
        else:
            node.prev = self.tail
            self.tail.next = node
            self.tail = node
        self._size += 1
        return node

    def __iter__(self):
        node = self.head
        while node:
            yield node.data
            node = node.next

    def reversed(self):
        node = self.tail
        while node:
            yield node.data
            node = node.prev

    def __len__(self):
        return self._size
