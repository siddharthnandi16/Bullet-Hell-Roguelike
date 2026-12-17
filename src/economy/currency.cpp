#include "currency.h"
#include "gameplay/wave_runner.h"

int Ledger::currency(){
return currency_;
}

int Ledger::score(){
    return score_;
}

void Ledger::earn(int amount){
    currency_ += amount;
    score_ += amount;
}

bool Ledger::spend(int amount){
if(amount > currency_) return false;
currency_ -= amount;
return true;
}
