package main

func main() {
    seconds := input()
    hours := seconds / 3600
    minutes := seconds / 60 % 60
    println(hours, minutes, seconds % 60)
}
