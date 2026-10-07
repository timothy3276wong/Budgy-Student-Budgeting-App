// Import React functions that let us manage state, effects, and references
import { useEffect, useMemo, useRef, useState } from "react";

// Import the page layout and CSS styling
import Layout from "../components/Layout.jsx";
import "./Transactions.css";


// Constants

// List of categories that a transaction can belong to
const CATEGORIES = ["Income", "Expenses", "Student Fees", "Groceries", "Housing"];

// Categories that can be selected as filters
// "All" means show every transaction
const FILTERS = ["All", ...CATEGORIES];

// Number of transactions shown on each page
const PAGE_SIZE = 4;



// Sample transactions used when the page first loads
const INITIAL_TRANSACTIONS = [
    { id: 1, name: "Metro", category: "Groceries", date: "2026-09-24", amount: -65.0 },
    { id: 2, name: "Kingston Landlords", category: "Housing", date: "2026-09-23", amount: -700.0 },
    { id: 3, name: "Stages", category: "Expenses", date: "2026-09-15", amount: -15.0 },
    { id: 4, name: "McDonald's (Job)", category: "Income", date: "2026-09-06", amount: 125.0 },
    { id: 5, name: "Queen's Tuition", category: "Student Fees", date: "2026-09-05", amount: -3200.0 },
    { id: 6, name: "Food Basics", category: "Groceries", date: "2026-09-04", amount: -48.35 },
    { id: 7, name: "OSAP Disbursement", category: "Income", date: "2026-09-02", amount: 2800.0 },
    { id: 8, name: "Campus Bookstore", category: "Student Fees", date: "2026-09-01", amount: -182.4 },
    { id: 9, name: "Utilities Kingston", category: "Housing", date: "2026-08-30", amount: -86.12 },
    { id: 10, name: "Spotify", category: "Expenses", date: "2026-08-28", amount: -6.99 },
    { id: 11, name: "No Frills", category: "Groceries", date: "2026-08-26", amount: -52.8 },
    { id: 12, name: "McDonald's (Job)", category: "Income", date: "2026-08-23", amount: 140.0 },
    { id: 13, name: "Kingston Transit", category: "Expenses", date: "2026-08-20", amount: -26.0 },
    { id: 14, name: "Student Activity Fee", category: "Student Fees", date: "2026-08-18", amount: -95.0 },
    { id: 15, name: "Kingston Landlords", category: "Housing", date: "2026-08-15", amount: -700.0 },
];


// Connects each category to a CSS class
// This allows each category to have its own appearance
const CATEGORY_CLASS = {
    Income: "tx-cat--income",
    Expenses: "tx-cat--expenses",
    //in quotation cuz cant have spaces in names
    "Student Fees": "tx-cat--fees",
    Groceries: "tx-cat--groceries",
    Housing: "tx-cat--housing",
};


// Converts a date such as 2026-09-24 into a readable date
// Example: 2026-09-24 → Sep 24, 2026
function formatDate(iso) {
    // Split the date into year, month, and day
    const [y, m, d] = iso.split("-").map(Number);

    // Create a date and convert it to a readable format
    return new Date(y, m - 1, d).toLocaleDateString("en-US", {
        month: "short",
        day: "numeric",
        year: "numeric",
    });
}


// Converts a number into a money format
// Example: -65 → -$65.00
// Example: 125 → +$125.00
function formatAmount(amount) {
    // Choose + for income and - for expenses
    const sign = amount < 0 ? "-" : "+";

    // Make the number positive for display and add the dollar sign
    return `${sign}$${Math.abs(amount).toLocaleString("en-US", {
        minimumFractionDigits: 2,
        maximumFractionDigits: 2,
    })}`;
}


// Creates the clickable category button/dropdown
function CategorySelect({ value, onChange }) {

    // Keeps track of whether the dropdown is open
    const [open, setOpen] = useState(false);

    // Keeps a reference to the dropdown element
    const ref = useRef(null);


    // Runs when the dropdown opens or closes
    useEffect(() => {

        // If the dropdown is closed, there is nothing to do
        if (!open) return;


        // Close the dropdown if the user clicks somewhere outside it
        const handleClick = (e) => {
            if (ref.current && !ref.current.contains(e.target)) {
                setOpen(false);
            }
        };


        // Close the dropdown if the user presses Escape
        const handleKey = (e) => {
            if (e.key === "Escape") {
                setOpen(false);
            }
        };


        // Listen for mouse clicks and keyboard presses
        document.addEventListener("mousedown", handleClick);
        document.addEventListener("keydown", handleKey);


        // Remove the listeners when the dropdown closes
        return () => {
            document.removeEventListener("mousedown", handleClick);
            document.removeEventListener("keydown", handleKey);
        };

    }, [open]);


    // Display the category button and dropdown menu
    return (
        <div className="tx-cat-select" ref={ref}>

            {/* Button that opens/closes the category menu */}
            <button
                type="button"
                className={`tx-cat ${CATEGORY_CLASS[value]}`}
                onClick={() => setOpen((o) => !o)}
            >
                {value}
                <span className="tx-cat-caret">▾</span>
            </button>


            {/* Only show the menu when open */}
            {open && (
                <ul className="tx-cat-menu">

                    {/* Create an option for every category */}
                    {CATEGORIES.map((cat) => (
                        <li key={cat}>
                            <button
                                type="button"
                                onClick={() => {

                                    // Change the transaction's category
                                    onChange(cat);

                                    // Close the dropdown
                                    setOpen(false);
                                }}
                            >

                                {/* Small dot showing the category */}
                                <span className={`tx-dot ${CATEGORY_CLASS[cat]}`} />

                                {cat}

                                {/* Show a checkmark beside the selected category */}
                                {cat === value && (
                                    <span className="tx-check">✓</span>
                                )}

                            </button>
                        </li>
                    ))}

                </ul>
            )}

        </div>
    );
}



// Creates the popup window used to add a new transaction
function AddTransactionModal({ onClose, onAdd }) {

    // Get today's date
    const today = new Date().toISOString().slice(0, 10);


    // Stores all of the information entered into the form
    const [form, setForm] = useState({
        name: "",
        category: "Groceries",
        date: today,
        amount: "",
        type: "expense",
    });


    // Stores an error message if the user enters invalid information
    const [error, setError] = useState("");


    // Updates one field in the form
    const update = (field) => (e) =>
        setForm({ ...form, [field]: e.target.value });


    // Runs when the user clicks the Add button
    const handleSubmit = (e) => {

        // Prevent the page from refreshing
        e.preventDefault();

        // Convert the amount from text into a number
        const value = parseFloat(form.amount);


        // Make sure the user entered a name
        if (!form.name.trim()) {
            return setError("Please enter a name.");
        }


        // Make sure the amount is a valid positive number
        if (isNaN(value) || value <= 0) {
            return setError("Please enter an amount greater than 0.");
        }


        // Send the new transaction back to the main page
        onAdd({
            name: form.name.trim(),
            category: form.category,
            date: form.date,

            // Income is positive, expenses are negative
            amount: form.type === "income" ? value : -value,
        });
    };


    return (
        <div className="tx-modal-backdrop">

            {/* Form containing the new transaction information */}
            <form
                className="tx-modal"
                onSubmit={handleSubmit}
            >

                <h2>Add Transaction</h2>

                {/* Transaction name */}
                <label>
                    Name
                    <input
                        value={form.name}
                        onChange={update("name")}
                        placeholder="e.g. Metro"
                    />
                </label>


                {/* Transaction type and amount */}
                <div className="tx-modal-row">

                    <label>
                        Type

                        <select
                            value={form.type}
                            onChange={update("type")}
                        >
                            <option value="expense">Purchase</option>
                            <option value="income">Income</option>
                        </select>

                    </label>


                    <label>
                        Amount ($)

                        <input
                            type="number"
                            step="0.01"
                            min="0"
                            value={form.amount}
                            onChange={update("amount")}
                        />

                    </label>

                </div>


                {/* Category and date */}
                <div className="tx-modal-row">

                    <label>
                        Category

                        <select
                            value={form.category}
                            onChange={update("category")}
                        >
                            {CATEGORIES.map((c) => (
                                <option key={c}>{c}</option>
                            ))}
                        </select>

                    </label>


                    <label>
                        Date

                        <input
                            type="date"
                            value={form.date}
                            onChange={update("date")}
                        />

                    </label>

                </div>


                {/* Show an error message if the form is invalid */}
                {error && (
                    <p className="tx-modal-error">{error}</p>
                )}


                {/* Cancel and Add buttons */}
                <div className="tx-modal-actions">

                    <button
                        type="button"
                        onClick={onClose}
                    >
                        Cancel
                    </button>

                    <button type="submit">
                        Add
                    </button>

                </div>

            </form>
        </div>
    );
}



// Main component for the Transactions page
function Transactions() {

    // Stores all transactions
    const [transactions, setTransactions] =
        useState(INITIAL_TRANSACTIONS);

    // Stores the currently selected category filter
    const [filter, setFilter] = useState("All");

    // Stores what the user types into the search bar
    const [search, setSearch] = useState("");

    // Stores the current page number
    const [page, setPage] = useState(1);

    // Controls whether the Add Transaction popup is visible
    const [showAdd, setShowAdd] = useState(false);
//filter

    // Creates the list of transactions that should currently be displayed
    const filtered = useMemo(() => {

        // Convert the search text to lowercase
        const q = search.trim().toLowerCase();

        return transactions

            // First filter by category
            .filter((t) =>
                filter === "All" || t.category === filter
            )

            // Then filter by the search text
            .filter((t) =>
                !q ||
                t.name.toLowerCase().includes(q) ||
                t.category.toLowerCase().includes(q)
            )

            // Sort newest transactions first
            .sort((a, b) =>
                b.date.localeCompare(a.date)
            );

    }, [transactions, filter, search]);



    // Calculate how many pages are needed
    const totalPages = Math.max(
        1,
        Math.ceil(filtered.length / PAGE_SIZE)
    );

    // Make sure the current page is valid
    const currentPage = Math.min(page, totalPages);

    // Find where the current page starts
    const start = (currentPage - 1) * PAGE_SIZE;

    // Get only the transactions for the current page
    const pageItems = filtered.slice(
        start,
        start + PAGE_SIZE
    );


    // Whenever the search or filter changes,
    // go back to page 1
    useEffect(() => {
        setPage(1);
    }, [filter, search]);



    // Changes the category of one transaction
    const changeCategory = (id, category) => {

        setTransactions((prev) =>
            prev.map((t) =>
                t.id === id
                    ? { ...t, category }
                    : t
            )
        );
    };



    // Adds a new transaction to the list
    const addTransaction = (tx) => {

        // Add the new transaction to the beginning of the list
        setTransactions((prev) => [
            { ...tx, id: Date.now() },
            ...prev
        ]);

        // Close the popup
        setShowAdd(false);

        // Show all categories
        setFilter("All");

        // Return to page 1
        setPage(1);
    };


  

    return (
        <Layout title="Transactions">

            <div className="tx-page">

                {/* SEARCH + ADD BUTTON */}

                <div className="tx-toolbar">

                    {/* Search bar */}
                    <div className="tx-search">

                        <input
                            type="text"
                            placeholder="Search Transactions"
                            value={search}

                            // Update search whenever the user types
                            onChange={(e) =>
                                setSearch(e.target.value)
                            }
                        />

                    </div>


                    {/* Opens the Add Transaction popup */}
                    <button
                        className="tx-add-btn"
                        onClick={() => setShowAdd(true)}
                    >
                        + Add Transaction
                    </button>

                </div>


                {}

                <div className="tx-filters">

                    {/* Create one filter button for each category */}
                    {FILTERS.map((f) => (
                        <button
                            key={f}

                            // Highlight the currently selected filter
                            className={`tx-chip ${
                                filter === f ? "is-active" : ""
                            }`}

                            // Change the filter when clicked
                            onClick={() => setFilter(f)}
                        >
                            {f}
                        </button>
                    ))}

                </div>


                {/* TRANSACTION TABLE */}

                <div className="tx-card">

                    <h3 className="tx-card-title">
                        Recent Transactions
                    </h3>


                    {/* Table headings */}
                    <div className="tx-table">

                        <div className="tx-row tx-row--head">
                            <span>Transaction</span>
                            <span>Category</span>
                            <span>Date</span>
                            <span>Amount</span>
                        </div>


                        {/* If there are no transactions, show a message */}
                        {pageItems.length === 0 ? (

                            <p className="tx-empty">
                                No transactions found.
                            </p>

                        ) : (

                            // Otherwise display each transaction
                            pageItems.map((t) => (

                                <div
                                    className="tx-row"
                                    key={t.id}
                                >

                                    {/* Transaction name */}
                                    <span className="tx-name">
                                        {t.name}
                                    </span>


                                    {/* Category dropdown */}
                                    <span>
                                        <CategorySelect
                                            value={t.category}

                                            // Update this transaction's category
                                            onChange={(cat) =>
                                                changeCategory(t.id, cat)
                                            }
                                        />
                                    </span>


                                    {/* Formatted transaction date */}
                                    <span className="tx-date">
                                        {formatDate(t.date)}
                                    </span>


                                    {/* Transaction amount */}
                                    <span
                                        className={`tx-amount ${
                                            t.amount < 0
                                                ? "is-neg"
                                                : "is-pos"
                                        }`}
                                    >
                                        {formatAmount(t.amount)}
                                    </span>

                                </div>
                            ))
                        )}

                    </div>


                    {/* PAGINATION*/}

                    <div className="tx-footer">

                        {/* Show how many transactions are currently visible */}
                        <span>
                            Showing{" "}
                            {filtered.length === 0 ? 0 : start + 1}
                            {" "}to{" "}
                            {start + pageItems.length}
                            {" "}of{" "}
                            {filtered.length} items
                        </span>


                        <div className="tx-pager">

                            {/* Go to previous page */}
                            <button
                                disabled={currentPage === 1}
                                onClick={() =>
                                    setPage(currentPage - 1)
                                }
                            >
                                Back
                            </button>


                            {/* Go to next page */}
                            <button
                                disabled={currentPage === totalPages}
                                onClick={() =>
                                    setPage(currentPage + 1)
                                }
                            >
                                Next
                            </button>

                        </div>

                    </div>

                </div>

            </div>


            {/* Show the Add Transaction popup when showAdd is true */}
            {showAdd && (
                <AddTransactionModal
                    onClose={() => setShowAdd(false)}
                    onAdd={addTransaction}
                />
            )}

        </Layout>
    );
}


// Export the page so it can be used by the rest of the application
export default Transactions;