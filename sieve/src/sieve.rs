use std::collections::HashMap;
use std::hash::Hash;

type NodeId = usize;

#[derive(Debug, Clone)]
struct Node<K, V> {
    key: K,
    value: V,
    visited: bool, // 1 (true) = visited, 0 (false) = not visited
    prev: Option<NodeId>,
    next: Option<NodeId>,
}

#[derive(Debug, Clone)]
pub struct Sieve<K: Hash + Eq + Clone, V> {
    capacity: usize,
    nodes: Vec<Node<K, V>>,
    hand: Option<NodeId>,
    key_to_node: HashMap<K, NodeId>,
    head: Option<NodeId>,
    tail: Option<NodeId>,
}

impl<K: Hash + Eq + Clone, V> Sieve<K, V> {
    pub fn new(capacity: usize) -> Self {
        assert!(capacity > 0);
        Self {
            capacity,
            nodes: Vec::with_capacity(capacity),
            hand: None,
            key_to_node: HashMap::with_capacity(capacity),
            head: None,
            tail: None,
        }
    }

    pub fn get(&mut self, key: &K) -> Option<&V> {
        if let Some(node_id) = self.key_to_node.get(key) {
            self.nodes[*node_id].visited = true; // gets marked visited
            return Some(&self.nodes[*node_id].value); // reference to value
        }
        None
    }

    pub fn insert(&mut self, key: K, value: V) -> Option<(K, V)> {
        todo!()
    }

    fn evict(&mut self) -> NodeId {
        // current hand or default tail
        let mut hand = self.hand.or(self.tail).unwrap();

        // loop until we get an unvisited node, that is our eviction node
        while self.nodes[hand].visited {
            self.nodes[hand].visited = false;
            hand = self.nodes[hand].prev.or(self.tail).unwrap();
        }

        self.hand = self.nodes[hand].prev;
        self.key_to_node.remove(&self.nodes[hand].key);
        self.unlink(hand);
        hand
    }

    fn link_at_head(&mut self, id: NodeId) {
        match self.head {
            None => {
                self.nodes[id].prev = None;
                self.nodes[id].next = None;
                self.head = Some(id);
                self.tail = Some(id);
            }
            Some(old_head) => {
                self.nodes[id].prev = None;
                self.nodes[id].next = Some(old_head);
                self.nodes[old_head].prev = Some(id);
                self.head = Some(id);
            }
        }
    }

    fn unlink(&mut self, id: NodeId) {
        match self.nodes[id].prev {
            // no prev means it's the head
            None => {
                self.head = self.nodes[id].next;
            }
            Some(prev) => {
                self.nodes[prev].next = self.nodes[id].next;
            }
        }
        match self.nodes[id].next {
            // no next means it's the tail
            None => {
                self.tail = self.nodes[id].prev;
            }
            Some(next) => {
                self.nodes[next].prev = self.nodes[id].prev;
            }
        }
    }
}
