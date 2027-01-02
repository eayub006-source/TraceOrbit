#pragma once

// Financial transaction record (Eshal Ayub's module).
// Amount is a positive magnitude; type determines whether it is inflow or outflow.

#include <string>

enum class TransactionType {
    Purchase,
    Sale,
    TransportExpense,
    RerouteExpense,
    OtherExpense
};

struct Transaction {
    int transactionID = 0;
    int shipmentID = 0;
    TransactionType type = TransactionType::OtherExpense;
    long long amount = 0;
    int timestampMinutes = 0;
    std::string description;
};
