package main

type Bob struct {
	a int
	b int
}

func ww(c int) {
	print(c)
}

func main() {
	bob1 := &Bob{1, 2}

	println(bob1.a, bob1.b)
}
