package main

type Account struct {
    balance int
}

func transfer(from *Account, to *Account, amount int) {
    if amount <= 0 || amount > from.balance {
        return
    }
    from.balance = from.balance - amount
    to.balance = to.balance + amount
}

func main() {
    a := &Account{100}
    b := &Account{20}

    transfer(a, b, 30)
    println(a.balance, b.balance)

    transfer(a, b, 90)
    println(a.balance, b.balance)
}
