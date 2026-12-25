use std::collections::HashMap;
use std::hash::Hash;

use crate::Cache;

type NodeId = usize;

#[derive(Debug, Clone)]
struct Node<K, V> {
    key: K,
    value: V,
    prev: Option<NodeId>,
    next: Option<NodeId>,
}

#[derive(Debug, Clone)]
pub struct Lru<K: Hash + Eq + Clone, V> {
    capacity: usize,
    nodes: Vec<Node<K, V>>,
    key_to_node: HashMap<K, NodeId>,
    head: Option<NodeId>,
    tail: Option<NodeId>,
}

impl<K: Hash + Eq + Clone, V> Lru<K, V> {
    pub fn new(capacity: usize) -> Self {
        assert!(capacity > 0);
        Self {
            capacity,
            nodes: Vec::with_capacity(capacity),
            key_to_node: HashMap::with_capacity(capacity),
            head: None,
            tail: None,
        }
    }

    fn evict(&mut self) -> NodeId {
        // tail is the least recently used node, that is our eviction node
        let tail = self.tail.unwrap();
        self.key_to_node.remove(&self.nodes[tail].key);
        self.unlink(tail);
        tail
    }

    // on hit, node is moved to head
    fn move_to_head(&mut self, id: NodeId) {
        self.unlink(id);
        self.link_at_head(id);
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

impl<K: Hash + Eq + Clone, V> Cache<K, V> for Lru<K, V> {
    fn get(&mut self, key: &K) -> Option<&V> {
        if let Some(&node_id) = self.key_to_node.get(key) {
            self.move_to_head(node_id); // hit moves it to the head
            return Some(&self.nodes[node_id].value); // reference to value
        }
        None
    }

    fn insert(&mut self, key: K, value: V) -> Option<(K, V)> {
        // already exists so just update the value and move it to the head
        if let Some(&node_id) = self.key_to_node.get(&key) {
            self.nodes[node_id].value = value;
            self.move_to_head(node_id);
            return None;
        }

        let node = Node {
            key: key.clone(),
            value,
            prev: None,
            next: None,
        };

        let mut evicted = None;

        // index where the node got added
        let id = if self.nodes.len() == self.capacity {
            let id = self.evict();
            let old = std::mem::replace(&mut self.nodes[id], node);
            evicted = Some((old.key, old.value));
            id
        } else {
            self.nodes.push(node);
            self.nodes.len() - 1
        };

        // map the key to its node id
        self.key_to_node.insert(key, id);
        self.link_at_head(id);
        evicted
    }
}
