package main

type Node struct {
    value int
    next *Node
}

func main() {
    n := input()
    var head *Node

    for i := 0; i < n; i++ {
        head = &Node{input(), head}
    }

    for head != nil {
        println(head.value)
        head = head.next
    }
}
