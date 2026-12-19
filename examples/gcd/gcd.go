package main

func gcd(a int, b int) int {
    for b != 0 {
        r := a % b
        a = b
        b = r
    }
    return a
}

func main() {
    a := input()
    b := input()
    println(gcd(a, b))
}
