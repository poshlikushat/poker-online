#include <crow.h>
#include <poker/Deck.hpp>
#include <poker/evaluator.hpp>
#include <iostream>


int main() {
    using poker::Card;
    int a = poker::evaluate({Card{12,'h'}, Card{11,'h'}, Card{10,'h'}, Card{9,'h'}, Card{8,'h'}});   // роял-флеш
    int b = poker::evaluate({Card{7,'c'}, Card{7,'d'}, Card{7,'h'}, Card{7,'s'}, Card{0,'c'}});      // каре девяток
    std::cout << a << " " << b << "\n";
}