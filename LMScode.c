/*
  Library Management System - Raylib GUI Version
  Project C-GUI - FINAL INTEGRATED CODE

  Compile (macOS):
    gcc user.c -o user -I/opt/homebrew/include -L/opt/homebrew/lib -lraylib -framework OpenGL -framework Cocoa -framework IOKit -framework CoreAudio

  (Ensure raylib is installed via brew and raygui.h is in the same folder)
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "raylib.h" // Raylib library

// Defines and includes for raygui
#define RAYGUI_IMPLEMENTATION
#include "raygui.h" // Raygui header (must be in same folder)

/* ---------- (UNCHANGED) CONFIG / CONSTANTS ---------- */
#define BOOKS_FILE "books.dat"
#define USERS_FILE "users.dat"
#define TXNS_FILE "transactions.dat"
#define MAX_TITLE 100
#define MAX_AUTHOR 60
#define MAX_SUBJECT 40
#define MAX_NAME 60
#define MAX_USERNAME 40
#define MAX_PASSWORD 30
#define FINE_PER_DAY 10
#define SECONDS_PER_DAY 86400

/* ---------- (UNCHANGED) STRUCTS ---------- */

typedef struct
{
    int id;
    char title[MAX_TITLE];
    char author[MAX_AUTHOR];
    char subject[MAX_SUBJECT];
    int total_copies;
    int available_copies;
} Book;

typedef struct
{
    int id;
    char name[MAX_NAME];
    char username[MAX_USERNAME];
    char password[MAX_PASSWORD];
    char role[16]; /* "admin" or "student" */
} User;

typedef struct
{
    int id;
    int book_id;
    int user_id;
    time_t issue_time;
    time_t due_time;
    time_t return_time; /* 0 if not returned */
    double fine_paid;
} Transaction;

/* ---------- (NEW GUI) State Management ---------- */

// Screen state
typedef enum GameScreen
{
    SCREEN_LOGIN = 0,
    SCREEN_ADMIN_MENU,
    SCREEN_STUDENT_MENU,

    // Book Screens
    SCREEN_ADMIN_BOOKS,
    SCREEN_ADMIN_VIEW_BOOKS,
    SCREEN_ADMIN_ADD_BOOK,
    SCREEN_ADMIN_EDIT_BOOK,
    SCREEN_ADMIN_DELETE_BOOK,
    SCREEN_SEARCH_BOOKS, // Shared

    // User Screens
    SCREEN_ADMIN_USERS,
    SCREEN_ADMIN_VIEW_USERS,
    SCREEN_ADMIN_ADD_USER,
    SCREEN_ADMIN_EDIT_USER,
    SCREEN_ADMIN_DELETE_USER,

    // Transaction Screens
    SCREEN_ADMIN_ISSUE_RETURN,
    SCREEN_ADMIN_ISSUE_BOOK,
    SCREEN_ADMIN_RETURN_BOOK,
    SCREEN_ADMIN_VIEW_TRANSACTIONS,

    // Report Screens
    SCREEN_ADMIN_REPORTS,
    SCREEN_REPORT_OVERDUE,
    SCREEN_REPORT_FINES,
    SCREEN_REPORT_POPULAR,
    SCREEN_REPORT_USER_HISTORY_PROMPT,
    SCREEN_REPORT_USER_HISTORY_VIEW,
    SCREEN_REPORT_BOOK_HISTORY_PROMPT,
    SCREEN_REPORT_BOOK_HISTORY_VIEW,

    // Student Screens
    SCREEN_STUDENT_MY_HISTORY

} GameScreen;

// Global state to hold all info
typedef struct
{
    GameScreen currentScreen;
    GameScreen lastScreen; // For 'Back' buttons
    User loggedInUser;
    int isLoggedIn;
    int isAdmin;

    // Login
    char loginUserBuff[MAX_USERNAME];
    char loginPassBuff[MAX_PASSWORD];
    bool loginUserEditMode;
    bool loginPassEditMode;
    const char *loginStatusMsg;

    // Add Book
    char addBookTitle[MAX_TITLE];
    char addBookAuthor[MAX_AUTHOR];
    char addBookSubject[MAX_SUBJECT];
    int addBookCopies;
    bool addBookCopiesEditMode;
    bool addBookTitleEditMode;
    bool addBookAuthorEditMode;
    bool addBookSubjectEditMode;
    const char *addBookStatusMsg;

    // View Books
    Book *bookListCache;
    int bookListCount;
    Vector2 bookListScroll;
    int bookListActive;

    // Add User
    char addUserFullName[MAX_NAME];
    char addUserUsername[MAX_USERNAME];
    char addUserPassword[MAX_PASSWORD];
    int addUserRoleActive;
    bool addUserFullNameEditMode;
    bool addUserUsernameEditMode;
    bool addUserPasswordEditMode;
    const char *addUserStatusMsg;

    // View Users
    User *userListCache;
    int userListCount;
    Vector2 userListScroll;
    int userListActive;

    // Edit Book
    int editBookId;
    char editBookIdBuff[10];
    bool editBookIdEditMode;
    Book editBookData;
    long editBookPos;
    bool editBookLoaded;
    const char *editBookStatusMsg;

    // Edit User
    int editUserId;
    char editUserIdBuff[10];
    bool editUserIdEditMode;
    User editUserData;
    long editUserPos;
    bool editUserLoaded;
    const char *editUserStatusMsg;

    // Delete
    char deleteIdBuff[10];
    bool deleteIdEditMode;
    const char *deleteStatusMsg;

    // Issue/Return
    char issueBookIdBuff[10];
    char issueUserIdBuff[10];
    bool issueBookIdEditMode;
    bool issueUserIdEditMode;
    const char *issueStatusMsg;
    char returnBookIdBuff[10];
    bool returnBookIdEditMode;
    const char *returnStatusMsg;

    char returnMsgBuff[100];

    // View Transactions
    Transaction *txnListCache;
    int txnListCount;
    Vector2 txnListScroll;
    int txnListActive;

    // Search
    char searchBuff[MAX_TITLE];
    bool searchEditMode;
    int searchTypeActive; // 0=Title, 1=Author, 2=Subject
    Book *searchResults;
    int searchResultCount;
    Vector2 searchScroll;
    int searchActive;

    const char *searchStatusMsg;

    // Reports
    char reportIdBuff[10]; // For user/book history
    bool reportIdEditMode;
    const char *reportStatusMsg;
    Transaction *reportHistoryCache;
    int reportHistoryCount;
    Vector2 reportScroll;
    int reportActive;

    // Generic text report buffer
    char *reportText;

} GlobalState;

/* ---------- (UNCHANGED) UTILITIES ---------- */

int next_id_generic(const char *filename, size_t recsize)
{
    FILE *f = fopen(filename, "rb");
    if (!f)
        return 1;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    if (size == 0)
    {
        fclose(f);
        return 1;
    }
    long recs = size / recsize;
    fseek(f, (recs - 1) * recsize, SEEK_SET);
    int last_id = 0;
    if (fread(&last_id, sizeof(int), 1, f) != 1)
    {
        fclose(f);
        return (int)recs + 1;
    }
    fclose(f);
    return last_id + 1;
}

// Case-insensitive helper
void to_lowercase_inplace(char *s)
{
    for (int i = 0; s[i]; i++)
        if (s[i] >= 'A' && s[i] <= 'Z')
            s[i] += 32;
}

/* ---------- (REFACTORED & EXPANDED) DATABASE LOGIC (Backend) ---------- */

// --- Book DB ---
int db_add_book(Book *b)
{
    b->id = next_id_generic(BOOKS_FILE, sizeof(Book));
    b->available_copies = b->total_copies;
    FILE *f = fopen(BOOKS_FILE, "ab");
    if (!f)
    {
        return 0;
    }
    fwrite(b, sizeof(Book), 1, f);
    fclose(f);
    return 1;
}

int find_book_by_id(int id, Book *out, long *position)
{
    FILE *f = fopen(BOOKS_FILE, "rb");
    if (!f)
        return 0;
    Book b;
    long pos = 0;
    while (fread(&b, sizeof(Book), 1, f) == 1)
    {
        if (b.id == id)
        {
            if (out)
                *out = b;
            if (position)
                *position = pos;
            fclose(f);
            return 1;
        }
        pos += sizeof(Book);
    }
    fclose(f);
    return 0;
}

int db_update_book_at_pos(long pos, const Book *b)
{
    FILE *f = fopen(BOOKS_FILE, "r+b");
    if (!f)
        return 0;
    fseek(f, pos, SEEK_SET);
    fwrite(b, sizeof(Book), 1, f);
    fclose(f);
    return 1;
}

int db_delete_book(int id)
{
    FILE *f = fopen(BOOKS_FILE, "rb");
    if (!f)
        return 0;
    FILE *tmp = fopen("books_tmp.dat", "wb");
    if (!tmp)
    {
        fclose(f);
        return 0;
    }

    Book b;
    int found = 0;
    while (fread(&b, sizeof(Book), 1, f) == 1)
    {
        if (b.id == id)
        {
            found = 1;
            continue;
        }
        fwrite(&b, sizeof(Book), 1, tmp);
    }
    fclose(f);
    fclose(tmp);

    remove(BOOKS_FILE);
    rename("books_tmp.dat", BOOKS_FILE);
    return found;
}

Book *db_get_all_books(int *count)
{
    FILE *f = fopen(BOOKS_FILE, "rb");
    if (!f)
    {
        *count = 0;
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    *count = size / sizeof(Book);
    if (*count == 0)
    {
        fclose(f);
        return NULL;
    }
    Book *list = (Book *)malloc(size);
    if (!list)
    {
        *count = 0;
        fclose(f);
        return NULL;
    }
    fseek(f, 0, SEEK_SET);
    fread(list, sizeof(Book), *count, f);
    fclose(f);
    return list;
}

void db_free_book_list(Book *list)
{
    if (list)
        free(list);
}

Book *db_search_books(const char *query, int type, int *count)
{
    FILE *f = fopen(BOOKS_FILE, "rb");
    if (!f)
    {
        *count = 0;
        return NULL;
    }

    char lowerQuery[MAX_TITLE];
    strncpy(lowerQuery, query, MAX_TITLE);
    to_lowercase_inplace(lowerQuery);

    Book b;
    Book *list = NULL;
    *count = 0;

    while (fread(&b, sizeof(Book), 1, f) == 1)
    {
        char field[MAX_TITLE];
        if (type == 0)
            strncpy(field, b.title, sizeof(field));
        else if (type == 1)
            strncpy(field, b.author, sizeof(field));
        else
            strncpy(field, b.subject, sizeof(field));
        to_lowercase_inplace(field);

        if (strstr(field, lowerQuery))
        {
            (*count)++;
            list = (Book *)realloc(list, (*count) * sizeof(Book));
            list[(*count) - 1] = b;
        }
    }
    fclose(f);
    return list;
}

// --- User DB ---
int find_user_by_username(const char *username, User *out)
{
    FILE *f = fopen(USERS_FILE, "rb");
    if (!f)
        return 0;
    User u;
    while (fread(&u, sizeof(User), 1, f) == 1)
    {
        if (strcmp(u.username, username) == 0)
        {
            if (out)
                *out = u;
            fclose(f);
            return 1;
        }
    }
    fclose(f);
    return 0;
}

int find_user_by_id(int id, User *out, long *pos)
{
    FILE *f = fopen(USERS_FILE, "rb");
    if (!f)
        return 0;
    User u;
    long p = 0;
    while (fread(&u, sizeof(User), 1, f) == 1)
    {
        if (u.id == id)
        {
            if (out)
                *out = u;
            if (pos)
                *pos = p;
            fclose(f);
            return 1;
        }
        p += sizeof(User);
    }
    fclose(f);
    return 0;
}

int db_update_user_at_pos(long pos, const User *u)
{
    FILE *f = fopen(USERS_FILE, "r+b");
    if (!f)
        return 0;
    fseek(f, pos, SEEK_SET);
    fwrite(u, sizeof(User), 1, f);
    fclose(f);
    return 1;
}

int db_delete_user(int id)
{
    FILE *f = fopen(USERS_FILE, "rb");
    if (!f)
        return 0;
    FILE *tmp = fopen("users_tmp.dat", "wb");
    if (!tmp)
    {
        fclose(f);
        return 0;
    }
    User u;
    int found = 0;
    while (fread(&u, sizeof(User), 1, f) == 1)
    {
        if (u.id == id)
        {
            found = 1;
            continue;
        }
        fwrite(&u, sizeof(User), 1, tmp);
    }
    fclose(f);
    fclose(tmp);
    remove(USERS_FILE);
    rename("users_tmp.dat", USERS_FILE);
    return found;
}

User *db_get_all_users(int *count)
{
    FILE *f = fopen(USERS_FILE, "rb");
    if (!f)
    {
        *count = 0;
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    *count = size / sizeof(User);
    if (*count == 0)
    {
        fclose(f);
        return NULL;
    }
    User *list = (User *)malloc(size);
    if (!list)
    {
        *count = 0;
        fclose(f);
        return NULL;
    }
    fseek(f, 0, SEEK_SET);
    fread(list, sizeof(User), *count, f);
    fclose(f);
    return list;
}

void db_free_user_list(User *list)
{
    if (list)
        free(list);
}

int db_register_user(User *u)
{
    User temp;
    if (find_user_by_username(u->username, &temp))
    {
        return -1; // Username already exists
    }
    u->id = next_id_generic(USERS_FILE, sizeof(User));
    FILE *f = fopen(USERS_FILE, "ab");
    if (!f)
    {
        return 0;
    }
    fwrite(u, sizeof(User), 1, f);
    fclose(f);
    return 1;
}

// --- Auth DB ---
int db_authenticate(const char *username, const char *password, User *outUser, int *outIsAdmin)
{
    if (strcmp(username, "admin") == 0 && strcmp(password, "admin123") == 0)
    {
        *outIsAdmin = 1;
        outUser->id = 0;
        strcpy(outUser->name, "Default Admin");
        strcpy(outUser->username, "admin");
        strcpy(outUser->role, "admin");
        return 1;
    }
    User u;
    if (!find_user_by_username(username, &u))
        return 0;
    if (strcmp(u.password, password) == 0)
    {
        *outUser = u;
        *outIsAdmin = (strcmp(u.role, "admin") == 0);
        return 1;
    }
    return 0;
}

// --- Transaction DB ---
void db_save_transaction(const Transaction *t)
{
    FILE *f = fopen(TXNS_FILE, "ab");
    if (!f)
    {
        return;
    }
    fwrite(t, sizeof(Transaction), 1, f);
    fclose(f);
}

void db_update_transaction_at_pos(long pos, const Transaction *t)
{
    FILE *f = fopen(TXNS_FILE, "r+b");
    if (!f)
    {
        return;
    }
    fseek(f, pos, SEEK_SET);
    fwrite(t, sizeof(Transaction), 1, f);
    fclose(f);
}

int db_find_active_txn_by_book(int book_id, Transaction *out, long *pos)
{
    FILE *f = fopen(TXNS_FILE, "rb");
    if (!f)
        return 0;
    Transaction t;
    long p = 0;
    while (fread(&t, sizeof(Transaction), 1, f) == 1)
    {
        if (t.book_id == book_id && t.return_time == 0)
        {
            if (out)
                *out = t;
            if (pos)
                *pos = p;
            fclose(f);
            return 1;
        }
        p += sizeof(Transaction);
    }
    fclose(f);
    return 0;
}

void db_change_book_available(int book_id, int delta)
{
    Book b;
    long pos;
    if (!find_book_by_id(book_id, &b, &pos))
        return;
    b.available_copies += delta;
    if (b.available_copies < 0)
        b.available_copies = 0;
    if (b.available_copies > b.total_copies)
        b.available_copies = b.total_copies;
    db_update_book_at_pos(pos, &b);
}

Transaction *db_get_all_transactions(int *count)
{
    FILE *f = fopen(TXNS_FILE, "rb");
    if (!f)
    {
        *count = 0;
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    *count = size / sizeof(Transaction);
    if (*count == 0)
    {
        fclose(f);
        return NULL;
    }
    Transaction *list = (Transaction *)malloc(size);
    if (!list)
    {
        *count = 0;
        fclose(f);
        return NULL;
    }
    fseek(f, 0, SEEK_SET);
    fread(list, sizeof(Transaction), *count, f);
    fclose(f);
    return list;
}

Transaction *db_get_transactions_for_user(int user_id, int *count)
{
    FILE *f = fopen(TXNS_FILE, "rb");
    if (!f)
    {
        *count = 0;
        return NULL;
    }
    Transaction t;
    Transaction *list = NULL;
    *count = 0;
    while (fread(&t, sizeof(Transaction), 1, f) == 1)
    {
        if (t.user_id == user_id)
        {
            (*count)++;
            list = (Transaction *)realloc(list, (*count) * sizeof(Transaction));
            list[(*count) - 1] = t;
        }
    }
    fclose(f);
    return list;
}

Transaction *db_get_transactions_for_book(int book_id, int *count)
{
    FILE *f = fopen(TXNS_FILE, "rb");
    if (!f)
    {
        *count = 0;
        return NULL;
    }
    Transaction t;
    Transaction *list = NULL;
    *count = 0;
    while (fread(&t, sizeof(Transaction), 1, f) == 1)
    {
        if (t.book_id == book_id)
        {
            (*count)++;
            list = (Transaction *)realloc(list, (*count) * sizeof(Transaction));
            list[(*count) - 1] = t;
        }
    }
    fclose(f);
    return list;
}

void db_free_txn_list(Transaction *list)
{
    if (list)
        free(list);
}

/* ---------- (NEW GUI) SCREENS (Frontend) ---------- */

void DrawScreenLogin(GlobalState *state)
{
    float sw = GetScreenWidth();
    float sh = GetScreenHeight();
    float cw = 300;
    float ch = 220;
    Rectangle panel = {(sw - cw) / 2, (sh - ch) / 2, cw, ch};
    GuiWindowBox(panel, "Library Login");
    Rectangle userBoxRect = {panel.x + 100, panel.y + 50, 180, 25};
    Rectangle passBoxRect = {panel.x + 100, panel.y + 90, 180, 25};

    if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
    {
        if (CheckCollisionPointRec(GetMousePosition(), userBoxRect))
        {
            state->loginUserEditMode = true;
            state->loginPassEditMode = false;
        }
        else if (CheckCollisionPointRec(GetMousePosition(), passBoxRect))
        {
            state->loginUserEditMode = false;
            state->loginPassEditMode = true;
        }
        else
        {
            state->loginUserEditMode = false;
            state->loginPassEditMode = false;
        }
    }
    GuiLabel((Rectangle){panel.x + 20, panel.y + 50, 80, 25}, "Username:");
    if (GuiTextBox(userBoxRect, state->loginUserBuff, MAX_USERNAME, state->loginUserEditMode))
    {
        state->loginUserEditMode = false;
    }
    GuiLabel((Rectangle){panel.x + 20, panel.y + 90, 80, 25}, "Password:");
    if (GuiTextBox(passBoxRect, state->loginPassBuff, MAX_PASSWORD, state->loginPassEditMode))
    {
        state->loginPassEditMode = false;
    }
    if (state->loginStatusMsg)
    {
        DrawText(state->loginStatusMsg, panel.x + 100, panel.y + 125, 10, MAROON);
    }
    if (GuiButton((Rectangle){panel.x + 100, panel.y + 160, 100, 30}, "Login"))
    {
        state->loginUserEditMode = false;
        state->loginPassEditMode = false;
        User user;
        int isAdmin;
        if (db_authenticate(state->loginUserBuff, state->loginPassBuff, &user, &isAdmin))
        {
            state->isLoggedIn = 1;
            state->isAdmin = isAdmin;
            state->loggedInUser = user;
            state->loginStatusMsg = NULL;
            memset(state->loginPassBuff, 0, MAX_PASSWORD);
            if (isAdmin)
                state->currentScreen = SCREEN_ADMIN_MENU;
            else
                state->currentScreen = SCREEN_STUDENT_MENU;
        }
        else
        {
            state->loginStatusMsg = "Invalid username or password.";
        }
    }
}

void DrawScreenAdminMenu(GlobalState *state)
{
    GuiWindowBox((Rectangle){0, 0, GetScreenWidth(), GetScreenHeight()}, "Admin Dashboard");
    char welcomeMsg[100];
    sprintf(welcomeMsg, "Welcome, %s (ID: %d)", state->loggedInUser.name, state->loggedInUser.id);
    DrawText(welcomeMsg, 20, 40, 20, DARKGRAY);

    if (GuiButton((Rectangle){20, 80, 150, 40}, "Book Management"))
    {
        state->currentScreen = SCREEN_ADMIN_BOOKS;
    }
    if (GuiButton((Rectangle){20, 130, 150, 40}, "User Management"))
    {
        state->currentScreen = SCREEN_ADMIN_USERS;
    }
    if (GuiButton((Rectangle){20, 180, 150, 40}, "Issue/Return"))
    {
        state->currentScreen = SCREEN_ADMIN_ISSUE_RETURN;
    }
    if (GuiButton((Rectangle){20, 230, 150, 40}, "Reports"))
    {
        state->currentScreen = SCREEN_ADMIN_REPORTS;
    }
    if (GuiButton((Rectangle){20, GetScreenHeight() - 50, 100, 30}, "Logout"))
    {
        state->isLoggedIn = 0;
        state->isAdmin = 0;
        memset(state->loginUserBuff, 0, MAX_USERNAME);
        state->currentScreen = SCREEN_LOGIN;
        state->loginStatusMsg = "Logged out.";
    }
}

void DrawScreenStudentMenu(GlobalState *state)
{
    GuiWindowBox((Rectangle){0, 0, GetScreenWidth(), GetScreenHeight()}, "Student Dashboard");
    char welcomeMsg[100];
    sprintf(welcomeMsg, "Welcome, %s (ID: %d)", state->loggedInUser.name, state->loggedInUser.id);
    DrawText(welcomeMsg, 20, 40, 20, DARKGRAY);

    if (GuiButton((Rectangle){20, 80, 150, 40}, "Search Books"))
    {
        state->lastScreen = SCREEN_STUDENT_MENU;
        state->currentScreen = SCREEN_SEARCH_BOOKS;
        state->searchStatusMsg = NULL;
        memset(state->searchBuff, 0, MAX_TITLE);
        db_free_book_list(state->searchResults);
        state->searchResults = NULL;
        state->searchResultCount = 0;
    }
    if (GuiButton((Rectangle){20, 130, 150, 40}, "My Borrowing History"))
    {
        state->lastScreen = SCREEN_STUDENT_MENU;
        state->currentScreen = SCREEN_STUDENT_MY_HISTORY;
    }

    if (GuiButton((Rectangle){20, GetScreenHeight() - 50, 100, 30}, "Logout"))
    {
        state->isLoggedIn = 0;
        state->isAdmin = 0;
        memset(state->loginUserBuff, 0, MAX_USERNAME);
        state->currentScreen = SCREEN_LOGIN;
        state->loginStatusMsg = "Logged out.";
    }
}

// --- Book Module Screens ---

void DrawScreenAdminBooks(GlobalState *state)
{
    GuiWindowBox((Rectangle){0, 0, GetScreenWidth(), GetScreenHeight()}, "Book Management");

    if (GuiButton((Rectangle){20, 40, 150, 40}, "View All Books"))
    {
        db_free_book_list(state->bookListCache);
        state->bookListCache = db_get_all_books(&state->bookListCount);
        state->bookListScroll = (Vector2){0, 0};
        state->bookListActive = -1;
        state->currentScreen = SCREEN_ADMIN_VIEW_BOOKS;
    }
    if (GuiButton((Rectangle){20, 90, 150, 40}, "Add New Book"))
    {
        memset(state->addBookTitle, 0, MAX_TITLE);
        memset(state->addBookAuthor, 0, MAX_AUTHOR);
        memset(state->addBookSubject, 0, MAX_SUBJECT);
        state->addBookCopies = 1;
        state->addBookStatusMsg = NULL;
        state->currentScreen = SCREEN_ADMIN_ADD_BOOK;
    }
    if (GuiButton((Rectangle){20, 140, 150, 40}, "Edit Book"))
    {
        state->currentScreen = SCREEN_ADMIN_EDIT_BOOK;
        state->editBookLoaded = false;
        state->editBookStatusMsg = "Enter Book ID to load.";
        memset(state->editBookIdBuff, 0, 10);
    }
    if (GuiButton((Rectangle){20, 190, 150, 40}, "Delete Book"))
    {
        state->currentScreen = SCREEN_ADMIN_DELETE_BOOK;
        state->deleteStatusMsg = "Enter Book ID to delete.";
        memset(state->deleteIdBuff, 0, 10);
    }
    if (GuiButton((Rectangle){20, 240, 150, 40}, "Search Books"))
    {
        state->currentScreen = SCREEN_SEARCH_BOOKS;
        state->lastScreen = SCREEN_ADMIN_BOOKS;
        state->searchStatusMsg = NULL;
        memset(state->searchBuff, 0, MAX_TITLE);
        db_free_book_list(state->searchResults);
        state->searchResults = NULL;
        state->searchResultCount = 0;
    }

    if (GuiButton((Rectangle){20, GetScreenHeight() - 50, 100, 30}, "Back to Menu"))
    {
        state->currentScreen = SCREEN_ADMIN_MENU;
    }
}

void DrawScreenAdminViewBooks(GlobalState *state)
{
    GuiWindowBox((Rectangle){0, 0, GetScreenWidth(), GetScreenHeight()}, "View All Books");
    if (GuiButton((Rectangle){20, GetScreenHeight() - 50, 100, 30}, "Back"))
    {
        db_free_book_list(state->bookListCache);
        state->bookListCache = NULL;
        state->bookListCount = 0;
        state->currentScreen = SCREEN_ADMIN_BOOKS;
    }

    int listViewHeight = GetScreenHeight() - 100;
    Rectangle panel = {20, 40, GetScreenWidth() - 40, listViewHeight};

    if (state->bookListCount == 0)
    {
        DrawText("No books found in the database.", panel.x + 10, panel.y + 10, 20, GRAY);
        return;
    }

    int itemHeight = 20;
    char itemText[256];
    char *listItems[state->bookListCount];

    // Header
    sprintf(itemText, "%-4s %-30s %-20s %-15s %s", "ID", "Title", "Author", "Subject", "Copies (Avail/Total)");
    // --- (FIX) Removed panel.x + 5 ---
    GuiLabel((Rectangle){panel.x, panel.y + 10, panel.width - 10, itemHeight}, itemText);
    GuiLine((Rectangle){panel.x, panel.y + 30, panel.width, 1}, NULL);

    for (int i = 0; i < state->bookListCount; i++)
    {
        Book *b = &state->bookListCache[i];
        sprintf(itemText, "%-4d %-30.30s %-20.20s %-15.15s %d/%d",
                b->id, b->title, b->author, b->subject, b->available_copies, b->total_copies);
        listItems[i] = strdup(itemText);
    }

    // --- (FIX) listBounds now starts at panel.x ---
    Rectangle listBounds = {panel.x, panel.y + 35, panel.width, panel.height - 35};

    GuiListViewEx(
        listBounds,
        (const char **)listItems,
        state->bookListCount,
        &state->bookListActive, // scrollIndex
        &state->bookListActive, // active
        &state->bookListActive  // focus
    );

    /*
    for (int i = 0; i < state->bookListCount; i++) {
        free(listItems[i]);
    }
    */
}

void DrawScreenAdminAddBook(GlobalState *state)
{
    float sw = GetScreenWidth();
    float sh = GetScreenHeight();
    float cw = 400;
    float ch = 320;
    Rectangle panel = {(sw - cw) / 2, (sh - ch) / 2, cw, ch};
    GuiWindowBox(panel, "Add New Book");
    float labelX = panel.x + 20;
    float inputX = panel.x + 100;
    float inputW = panel.width - 120;
    float y = panel.y + 50;
    Rectangle titleRect = {inputX, y, inputW, 25};
    Rectangle authorRect = {inputX, y + 40, inputW, 25};
    Rectangle subjectRect = {inputX, y + 80, inputW, 25};
    Rectangle copiesRect = {inputX, y + 120, 100, 25};
    if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
    {
        if (CheckCollisionPointRec(GetMousePosition(), titleRect))
            state->addBookTitleEditMode = true, state->addBookAuthorEditMode = false, state->addBookSubjectEditMode = false, state->addBookCopiesEditMode = false;
        else if (CheckCollisionPointRec(GetMousePosition(), authorRect))
            state->addBookTitleEditMode = false, state->addBookAuthorEditMode = true, state->addBookSubjectEditMode = false, state->addBookCopiesEditMode = false;
        else if (CheckCollisionPointRec(GetMousePosition(), subjectRect))
            state->addBookTitleEditMode = false, state->addBookAuthorEditMode = false, state->addBookSubjectEditMode = true, state->addBookCopiesEditMode = false;
        else if (CheckCollisionPointRec(GetMousePosition(), copiesRect))
            state->addBookTitleEditMode = false, state->addBookAuthorEditMode = false, state->addBookSubjectEditMode = false, state->addBookCopiesEditMode = true;
        else
            state->addBookTitleEditMode = false, state->addBookAuthorEditMode = false, state->addBookSubjectEditMode = false, state->addBookCopiesEditMode = false;
    }
    GuiLabel((Rectangle){labelX, y, 80, 25}, "Title:");
    if (GuiTextBox(titleRect, state->addBookTitle, MAX_TITLE, state->addBookTitleEditMode))
        state->addBookTitleEditMode = false;
    y += 40;
    GuiLabel((Rectangle){labelX, y, 80, 25}, "Author:");
    if (GuiTextBox(authorRect, state->addBookAuthor, MAX_AUTHOR, state->addBookAuthorEditMode))
        state->addBookAuthorEditMode = false;
    y += 40;
    GuiLabel((Rectangle){labelX, y, 80, 25}, "Subject:");
    if (GuiTextBox(subjectRect, state->addBookSubject, MAX_SUBJECT, state->addBookSubjectEditMode))
        state->addBookSubjectEditMode = false;
    y += 40;
    GuiLabel((Rectangle){labelX, y, 80, 25}, "Copies:");
    if (GuiSpinner(copiesRect, NULL, &state->addBookCopies, 0, 1000, state->addBookCopiesEditMode))
        state->addBookCopiesEditMode = !state->addBookCopiesEditMode;
    y += 40;
    if (state->addBookStatusMsg)
        DrawText(state->addBookStatusMsg, inputX, y, 10, (state->addBookStatusMsg[0] == 'S') ? DARKGREEN : MAROON);
    y += 30;
    if (GuiButton((Rectangle){panel.x + (panel.width / 2) - 110, y, 100, 30}, "Save Book"))
    {
        if (strlen(state->addBookTitle) == 0)
            state->addBookStatusMsg = "Error: Title is required.";
        else if (state->addBookCopies <= 0)
            state->addBookStatusMsg = "Error: Copies must be > 0.";
        else
        {
            Book b = {0};
            strcpy(b.title, state->addBookTitle);
            strcpy(b.author, state->addBookAuthor);
            strcpy(b.subject, state->addBookSubject);
            b.total_copies = state->addBookCopies;
            if (db_add_book(&b))
            {
                state->addBookStatusMsg = "Success! Book saved.";
                memset(state->addBookTitle, 0, MAX_TITLE);
                memset(state->addBookAuthor, 0, MAX_AUTHOR);
                memset(state->addBookSubject, 0, MAX_SUBJECT);
                state->addBookCopies = 1;
            }
            else
                state->addBookStatusMsg = "Error: Could not write to file.";
        }
    }
    if (GuiButton((Rectangle){panel.x + (panel.width / 2) + 10, y, 100, 30}, "Back"))
    {
        state->currentScreen = SCREEN_ADMIN_BOOKS;
        state->addBookStatusMsg = NULL;
    }
}

void DrawScreenAdminEditBook(GlobalState *state)
{
    GuiWindowBox((Rectangle){0, 0, GetScreenWidth(), GetScreenHeight()}, "Edit Book");
    if (GuiButton((Rectangle){20, GetScreenHeight() - 50, 100, 30}, "Back"))
    {
        state->currentScreen = SCREEN_ADMIN_BOOKS;
    }

    Rectangle idRect = {100, 50, 80, 25};
    if (CheckCollisionPointRec(GetMousePosition(), idRect) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
        state->editBookIdEditMode = true;
    else if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
        state->editBookIdEditMode = false;

    GuiLabel((Rectangle){20, 50, 80, 25}, "Book ID:");
    if (GuiTextBox(idRect, state->editBookIdBuff, 10, state->editBookIdEditMode))
        state->editBookIdEditMode = false;

    if (GuiButton((Rectangle){190, 50, 80, 25}, "Load"))
    {
        state->editBookId = atoi(state->editBookIdBuff);
        if (find_book_by_id(state->editBookId, &state->editBookData, &state->editBookPos))
        {
            state->editBookLoaded = true;
            state->editBookStatusMsg = "Book loaded. Make changes and save.";
        }
        else
        {
            state->editBookLoaded = false;
            state->editBookStatusMsg = "Error: Book ID not found.";
        }
    }

    if (state->editBookStatusMsg)
    {
        DrawText(state->editBookStatusMsg, 20, 90, 10, (state->editBookStatusMsg[0] == 'E') ? MAROON : DARKGRAY);
    }

    if (state->editBookLoaded)
    {
        float y = 130;
        GuiLabel((Rectangle){20, y, 80, 25}, "Title:");
        GuiTextBox((Rectangle){100, y, 300, 25}, state->editBookData.title, MAX_TITLE, true);
        y += 40;
        GuiLabel((Rectangle){20, y, 80, 25}, "Author:");
        GuiTextBox((Rectangle){100, y, 300, 25}, state->editBookData.author, MAX_AUTHOR, true);
        y += 40;
        GuiLabel((Rectangle){20, y, 80, 25}, "Subject:");
        GuiTextBox((Rectangle){100, y, 300, 25}, state->editBookData.subject, MAX_SUBJECT, true);
        y += 40;
        GuiLabel((Rectangle){20, y, 80, 25}, "Total:");
        GuiSpinner((Rectangle){100, y, 100, 25}, NULL, &state->editBookData.total_copies, 0, 1000, true);
        y += 40;
        GuiLabel((Rectangle){20, y, 80, 25}, "Available:");
        GuiSpinner((Rectangle){100, y, 100, 25}, NULL, &state->editBookData.available_copies, 0, 1000, true);
        y += 60;

        if (GuiButton((Rectangle){100, y, 100, 30}, "Save Changes"))
        {
            if (state->editBookData.available_copies > state->editBookData.total_copies)
            {
                state->editBookStatusMsg = "Error: Available can't exceed total.";
            }
            else
            {
                if (db_update_book_at_pos(state->editBookPos, &state->editBookData))
                {
                    state->editBookStatusMsg = "Success! Book updated.";
                    state->editBookLoaded = false;
                }
                else
                {
                    state->editBookStatusMsg = "Error: Could not save to file.";
                }
            }
        }
    }
}

void DrawScreenAdminDeleteBook(GlobalState *state)
{
    GuiWindowBox((Rectangle){0, 0, GetScreenWidth(), GetScreenHeight()}, "Delete Book");
    if (GuiButton((Rectangle){20, GetScreenHeight() - 50, 100, 30}, "Back"))
    {
        state->currentScreen = SCREEN_ADMIN_BOOKS;
    }

    Rectangle idRect = {100, 50, 80, 25};
    if (CheckCollisionPointRec(GetMousePosition(), idRect) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
        state->deleteIdEditMode = true;
    else if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
        state->deleteIdEditMode = false;

    GuiLabel((Rectangle){20, 50, 80, 25}, "Book ID:");
    if (GuiTextBox(idRect, state->deleteIdBuff, 10, state->deleteIdEditMode))
        state->deleteIdEditMode = false;

    if (state->deleteStatusMsg)
    {
        DrawText(state->deleteStatusMsg, 20, 90, 10, (state->deleteStatusMsg[0] == 'S') ? DARKGREEN : MAROON);
    }

    if (GuiButton((Rectangle){190, 50, 120, 25}, "Confirm Delete"))
    {
        int id = atoi(state->deleteIdBuff);
        Transaction t;
        if (db_find_active_txn_by_book(id, &t, NULL))
        {
            state->deleteStatusMsg = "Error: Book is currently issued. Cannot delete.";
        }
        else
        {
            if (db_delete_book(id))
            {
                state->deleteStatusMsg = "Success! Book deleted.";
                memset(state->deleteIdBuff, 0, 10);
            }
            else
            {
                state->deleteStatusMsg = "Error: Book ID not found.";
            }
        }
    }
}

void DrawScreenSearchBooks(GlobalState *state)
{
    GuiWindowBox((Rectangle){0, 0, GetScreenWidth(), GetScreenHeight()}, "Search Books");
    if (GuiButton((Rectangle){20, GetScreenHeight() - 50, 100, 30}, "Back"))
    {
        state->currentScreen = state->lastScreen;
        db_free_book_list(state->searchResults);
        state->searchResults = NULL;
        state->searchResultCount = 0;
    }

    Rectangle searchRect = {20, 50, 300, 25};
    if (CheckCollisionPointRec(GetMousePosition(), searchRect) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
        state->searchEditMode = true;
    else if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
        state->searchEditMode = false;

    if (GuiTextBox(searchRect, state->searchBuff, MAX_TITLE, state->searchEditMode))
        state->searchEditMode = false;

    GuiToggleGroup((Rectangle){340, 50, 60, 25}, "Title;Author;Subject", &state->searchTypeActive);

    if (GuiButton((Rectangle){530, 50, 80, 25}, "Search"))
    {
        db_free_book_list(state->searchResults);
        state->searchResults = db_search_books(state->searchBuff, state->searchTypeActive, &state->searchResultCount);
    }

    int listViewHeight = GetScreenHeight() - 150;
    Rectangle panel = {20, 100, GetScreenWidth() - 40, listViewHeight};
    GuiLine((Rectangle){panel.x, panel.y, panel.width, 1}, NULL);

    if (state->searchResultCount == 0)
    {
        DrawText("No results. Enter a query and click Search.", panel.x + 10, panel.y + 10, 20, GRAY);
    }
    else
    {
        int itemHeight = 20;
        char itemText[256];
        char *listItems[state->searchResultCount];
        sprintf(itemText, "%-4s %-30s %-20s %-15s %s", "ID", "Title", "Author", "Subject", "Copies (Avail/Total)");
        // --- (FIX) Removed panel.x + 5 ---
        GuiLabel((Rectangle){panel.x, panel.y + 10, panel.width - 10, itemHeight}, itemText);
        GuiLine((Rectangle){panel.x, panel.y + 30, panel.width, 1}, NULL);

        for (int i = 0; i < state->searchResultCount; i++)
        {
            Book *b = &state->searchResults[i];
            sprintf(itemText, "%-4d %-30.30s %-20.20s %-15.15s %d/%d", b->id, b->title, b->author, b->subject, b->available_copies, b->total_copies);
            listItems[i] = strdup(itemText);
        }

        // --- (FIX) listBounds now starts at panel.x ---
        Rectangle listBounds = {panel.x, panel.y + 35, panel.width, panel.height - 35};

        GuiListViewEx(
            listBounds,
            (const char **)listItems,
            state->searchResultCount,
            &state->searchActive, // scrollIndex
            &state->searchActive, // active
            &state->searchActive  // focus
        );

        /*
        for (int i = 0; i < state->searchResultCount; i++) {
            free(listItems[i]);
        }
        */
    }
}

// --- User Module Screens ---

void DrawScreenAdminUsers(GlobalState *state)
{
    GuiWindowBox((Rectangle){0, 0, GetScreenWidth(), GetScreenHeight()}, "User Management");

    if (GuiButton((Rectangle){20, 40, 150, 40}, "View All Users"))
    {
        db_free_user_list(state->userListCache);
        state->userListCache = db_get_all_users(&state->userListCount);
        state->userListScroll = (Vector2){0, 0};
        state->userListActive = -1;
        state->currentScreen = SCREEN_ADMIN_VIEW_USERS;
    }
    if (GuiButton((Rectangle){20, 90, 150, 40}, "Register New User"))
    {
        memset(state->addUserFullName, 0, MAX_NAME);
        memset(state->addUserUsername, 0, MAX_USERNAME);
        memset(state->addUserPassword, 0, MAX_PASSWORD);
        state->addUserRoleActive = 0; // Default to student
        state->addUserStatusMsg = NULL;
        state->currentScreen = SCREEN_ADMIN_ADD_USER;
    }
    if (GuiButton((Rectangle){20, 140, 150, 40}, "Edit User"))
    {
        state->currentScreen = SCREEN_ADMIN_EDIT_USER;
        state->editUserLoaded = false;
        state->editUserStatusMsg = "Enter User ID to load.";
        memset(state->editUserIdBuff, 0, 10);
    }
    if (GuiButton((Rectangle){20, 190, 150, 40}, "Delete User"))
    {
        state->currentScreen = SCREEN_ADMIN_DELETE_USER;
        state->deleteStatusMsg = "Enter User ID to delete.";
        memset(state->deleteIdBuff, 0, 10);
    }

    if (GuiButton((Rectangle){20, GetScreenHeight() - 50, 100, 30}, "Back to Menu"))
    {
        state->currentScreen = SCREEN_ADMIN_MENU;
    }
}

void DrawScreenAdminViewUsers(GlobalState *state)
{
    GuiWindowBox((Rectangle){0, 0, GetScreenWidth(), GetScreenHeight()}, "View All Users");
    if (GuiButton((Rectangle){20, GetScreenHeight() - 50, 100, 30}, "Back"))
    {
        db_free_user_list(state->userListCache);
        state->userListCache = NULL;
        state->userListCount = 0;
        state->currentScreen = SCREEN_ADMIN_USERS;
    }

    int listViewHeight = GetScreenHeight() - 100;
    Rectangle panel = {20, 40, GetScreenWidth() - 40, listViewHeight};

    if (state->userListCount == 0)
    {
        DrawText("No users found in the database.", panel.x + 10, panel.y + 10, 20, GRAY);
        return;
    }

    int itemHeight = 20;
    char itemText[256];
    char *listItems[state->userListCount];

    // Header
    sprintf(itemText, "%-4s %-30s %-20s %-10s", "ID", "Name", "Username", "Role");
    // --- (THE FIX) ---
    // Set x to panel.x + 5 to match the list's 5px internal padding
    GuiLabel((Rectangle){panel.x + 5, panel.y + 10, panel.width - 10, itemHeight}, itemText);
    // --- (END FIX) ---
    GuiLine((Rectangle){panel.x, panel.y + 30, panel.width, 1}, NULL);

    for (int i = 0; i < state->userListCount; i++)
    {
        User *u = &state->userListCache[i];
        sprintf(itemText, "%-4d %-30.30s %-20.20s %-10s",
                u->id, u->name, u->username, u->role);
        listItems[i] = strdup(itemText);
    }

    Rectangle listBounds = {panel.x, panel.y + 35, panel.width, panel.height - 35};

    GuiListViewEx(
        listBounds,
        (const char **)listItems,
        state->userListCount,
        &state->userListActive, // scrollIndex
        &state->userListActive, // active
        &state->userListActive  // focus
    );

    /* ... (free loop) ... */
}

void DrawScreenAdminAddUser(GlobalState *state)
{
    float sw = GetScreenWidth();
    float sh = GetScreenHeight();
    float cw = 400;
    float ch = 360;
    Rectangle panel = {(sw - cw) / 2, (sh - ch) / 2, cw, ch};
    GuiWindowBox(panel, "Register New User");
    float labelX = panel.x + 20;
    float inputX = panel.x + 100;
    float inputW = panel.width - 120;
    float y = panel.y + 50;
    Rectangle nameRect = {inputX, y, inputW, 25};
    Rectangle userRect = {inputX, y + 40, inputW, 25};
    Rectangle passRect = {inputX, y + 80, inputW, 25};
    if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
    {
        if (CheckCollisionPointRec(GetMousePosition(), nameRect))
            state->addUserFullNameEditMode = true, state->addUserUsernameEditMode = false, state->addUserPasswordEditMode = false;
        else if (CheckCollisionPointRec(GetMousePosition(), userRect))
            state->addUserFullNameEditMode = false, state->addUserUsernameEditMode = true, state->addUserPasswordEditMode = false;
        else if (CheckCollisionPointRec(GetMousePosition(), passRect))
            state->addUserFullNameEditMode = false, state->addUserUsernameEditMode = false, state->addUserPasswordEditMode = true;
        else
            state->addUserFullNameEditMode = false, state->addUserUsernameEditMode = false, state->addUserPasswordEditMode = false;
    }
    GuiLabel((Rectangle){labelX, y, 80, 25}, "Full Name:");
    if (GuiTextBox(nameRect, state->addUserFullName, MAX_NAME, state->addUserFullNameEditMode))
        state->addUserFullNameEditMode = false;
    y += 40;
    GuiLabel((Rectangle){labelX, y, 80, 25}, "Username:");
    if (GuiTextBox(userRect, state->addUserUsername, MAX_USERNAME, state->addUserUsernameEditMode))
        state->addUserUsernameEditMode = false;
    y += 40;
    GuiLabel((Rectangle){labelX, y, 80, 25}, "Password:");
    if (GuiTextBox(passRect, state->addUserPassword, MAX_PASSWORD, state->addUserPasswordEditMode))
        state->addUserPasswordEditMode = false;
    y += 40;
    GuiLabel((Rectangle){labelX, y, 80, 25}, "Role:");
    GuiToggleGroup((Rectangle){inputX, y, 80, 25}, "Student;Admin", &state->addUserRoleActive);
    y += 40;
    if (state->addUserStatusMsg)
        DrawText(state->addUserStatusMsg, inputX, y, 10, (state->addUserStatusMsg[0] == 'S') ? DARKGREEN : MAROON);
    y += 30;
    if (GuiButton((Rectangle){panel.x + (panel.width / 2) - 110, y, 100, 30}, "Save User"))
    {
        if (strlen(state->addUserFullName) == 0 || strlen(state->addUserUsername) == 0 || strlen(state->addUserPassword) == 0)
            state->addUserStatusMsg = "Error: All fields are required.";
        else
        {
            User u = {0};
            strcpy(u.name, state->addUserFullName);
            strcpy(u.username, state->addUserUsername);
            strcpy(u.password, state->addUserPassword);
            strcpy(u.role, (state->addUserRoleActive == 0) ? "student" : "admin");
            int result = db_register_user(&u);
            if (result == 1)
            {
                state->addUserStatusMsg = "Success! User registered.";
                memset(state->addUserFullName, 0, MAX_NAME);
                memset(state->addUserUsername, 0, MAX_USERNAME);
                memset(state->addUserPassword, 0, MAX_PASSWORD);
            }
            else if (result == -1)
                state->addUserStatusMsg = "Error: Username already exists.";
            else
                state->addUserStatusMsg = "Error: Could not write to file.";
        }
    }
    if (GuiButton((Rectangle){panel.x + (panel.width / 2) + 10, y, 100, 30}, "Back"))
    {
        state->currentScreen = SCREEN_ADMIN_USERS;
        state->addUserStatusMsg = NULL;
    }
}

void DrawScreenAdminEditUser(GlobalState *state)
{
    GuiWindowBox((Rectangle){0, 0, GetScreenWidth(), GetScreenHeight()}, "Edit User");
    if (GuiButton((Rectangle){20, GetScreenHeight() - 50, 100, 30}, "Back"))
    {
        state->currentScreen = SCREEN_ADMIN_USERS;
    }

    Rectangle idRect = {100, 50, 80, 25};
    if (CheckCollisionPointRec(GetMousePosition(), idRect) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
        state->editUserIdEditMode = true;
    else if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
        state->editUserIdEditMode = false;

    GuiLabel((Rectangle){20, 50, 80, 25}, "User ID:");
    if (GuiTextBox(idRect, state->editUserIdBuff, 10, state->editUserIdEditMode))
        state->editUserIdEditMode = false;

    if (GuiButton((Rectangle){190, 50, 80, 25}, "Load"))
    {
        state->editUserId = atoi(state->editUserIdBuff);
        if (find_user_by_id(state->editUserId, &state->editUserData, &state->editUserPos))
        {
            state->editUserLoaded = true;
            state->editUserStatusMsg = "User loaded. Make changes and save.";
        }
        else
        {
            state->editUserLoaded = false;
            state->editUserStatusMsg = "Error: User ID not found.";
        }
    }

    if (state->editUserStatusMsg)
    {
        DrawText(state->editUserStatusMsg, 20, 90, 10, (state->editUserStatusMsg[0] == 'E') ? MAROON : DARKGRAY);
    }

    if (state->editUserLoaded)
    {
        float y = 130;
        GuiLabel((Rectangle){20, y, 80, 25}, "Name:");
        GuiTextBox((Rectangle){100, y, 300, 25}, state->editUserData.name, MAX_NAME, true);
        y += 40;
        GuiLabel((Rectangle){20, y, 80, 25}, "Username:");
        GuiTextBox((Rectangle){100, y, 300, 25}, state->editUserData.username, MAX_USERNAME, true);
        y += 40;
        GuiLabel((Rectangle){20, y, 80, 25}, "Password:");
        GuiTextBox((Rectangle){100, y, 300, 25}, state->editUserData.password, MAX_PASSWORD, true);
        y += 40;
        GuiLabel((Rectangle){20, y, 80, 25}, "Role:");
        int role = (strcmp(state->editUserData.role, "admin") == 0) ? 1 : 0;
        GuiToggleGroup((Rectangle){100, y, 80, 25}, "Student;Admin", &role);
        strcpy(state->editUserData.role, (role == 0) ? "student" : "admin");
        y += 60;

        if (GuiButton((Rectangle){100, y, 100, 30}, "Save Changes"))
        {
            if (db_update_user_at_pos(state->editUserPos, &state->editUserData))
            {
                state->editUserStatusMsg = "Success! User updated.";
                state->editUserLoaded = false;
            }
            else
            {
                state->editUserStatusMsg = "Error: Could not save to file.";
            }
        }
    }
}

void DrawScreenAdminDeleteUser(GlobalState *state)
{
    GuiWindowBox((Rectangle){0, 0, GetScreenWidth(), GetScreenHeight()}, "Delete User");
    if (GuiButton((Rectangle){20, GetScreenHeight() - 50, 100, 30}, "Back"))
    {
        state->currentScreen = SCREEN_ADMIN_USERS;
    }

    Rectangle idRect = {100, 50, 80, 25};
    if (CheckCollisionPointRec(GetMousePosition(), idRect) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
        state->deleteIdEditMode = true;
    else if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
        state->deleteIdEditMode = false;

    GuiLabel((Rectangle){20, 50, 80, 25}, "User ID:");
    if (GuiTextBox(idRect, state->deleteIdBuff, 10, state->deleteIdEditMode))
        state->deleteIdEditMode = false;

    if (state->deleteStatusMsg)
    {
        DrawText(state->deleteStatusMsg, 20, 90, 10, (state->deleteStatusMsg[0] == 'S') ? DARKGREEN : MAROON);
    }

    if (GuiButton((Rectangle){190, 50, 120, 25}, "Confirm Delete"))
    {
        int id = atoi(state->deleteIdBuff);
        // TODO: Check if user has active transactions
        if (db_delete_user(id))
        {
            state->deleteStatusMsg = "Success! User deleted.";
            memset(state->deleteIdBuff, 0, 10);
        }
        else
        {
            state->deleteStatusMsg = "Error: User ID not found.";
        }
    }
}

// --- Issue/Return Module Screens ---

void DrawScreenAdminIssueReturn(GlobalState *state)
{
    GuiWindowBox((Rectangle){0, 0, GetScreenWidth(), GetScreenHeight()}, "Issue/Return Management");

    if (GuiButton((Rectangle){20, 40, 150, 40}, "Issue Book"))
    {
        state->currentScreen = SCREEN_ADMIN_ISSUE_BOOK;
        state->issueStatusMsg = NULL;
        memset(state->issueBookIdBuff, 0, 10);
        memset(state->issueUserIdBuff, 0, 10);
    }
    if (GuiButton((Rectangle){20, 90, 150, 40}, "Return Book"))
    {
        state->currentScreen = SCREEN_ADMIN_RETURN_BOOK;
        state->returnStatusMsg = NULL;
        memset(state->returnBookIdBuff, 0, 10);
    }
    if (GuiButton((Rectangle){20, 140, 150, 40}, "View All Transactions"))
    {
        state->currentScreen = SCREEN_ADMIN_VIEW_TRANSACTIONS;
        db_free_txn_list(state->txnListCache);
        state->txnListCache = db_get_all_transactions(&state->txnListCount);
        state->txnListScroll = (Vector2){0, 0};
        state->txnListActive = -1;
    }
    if (GuiButton((Rectangle){20, GetScreenHeight() - 50, 100, 30}, "Back to Menu"))
    {
        state->currentScreen = SCREEN_ADMIN_MENU;
    }
}

void DrawScreenAdminIssueBook(GlobalState *state)
{
    GuiWindowBox((Rectangle){0, 0, GetScreenWidth(), GetScreenHeight()}, "Issue Book");
    if (GuiButton((Rectangle){20, GetScreenHeight() - 50, 100, 30}, "Back"))
    {
        state->currentScreen = SCREEN_ADMIN_ISSUE_RETURN;
    }

    float y = 50;
    Rectangle bookRect = {100, y, 80, 25};
    Rectangle userRect = {100, y + 40, 80, 25};

    if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
    {
        if (CheckCollisionPointRec(GetMousePosition(), bookRect))
            state->issueBookIdEditMode = true, state->issueUserIdEditMode = false;
        else if (CheckCollisionPointRec(GetMousePosition(), userRect))
            state->issueBookIdEditMode = false, state->issueUserIdEditMode = true;
        else
            state->issueBookIdEditMode = false, state->issueUserIdEditMode = false;
    }

    GuiLabel((Rectangle){20, y, 80, 25}, "Book ID:");
    if (GuiTextBox(bookRect, state->issueBookIdBuff, 10, state->issueBookIdEditMode))
        state->issueBookIdEditMode = false;
    y += 40;
    GuiLabel((Rectangle){20, y, 80, 25}, "User ID:");
    if (GuiTextBox(userRect, state->issueUserIdBuff, 10, state->issueUserIdEditMode))
        state->issueUserIdEditMode = false;
    y += 40;

    if (state->issueStatusMsg)
    {
        DrawText(state->issueStatusMsg, 20, y, 10, (state->issueStatusMsg[0] == 'S') ? DARKGREEN : MAROON);
    }
    y += 30;

    if (GuiButton((Rectangle){100, y, 100, 30}, "Issue"))
    {
        int book_id = atoi(state->issueBookIdBuff);
        int user_id = atoi(state->issueUserIdBuff);
        Book b;
        User u;
        if (!find_book_by_id(book_id, &b, NULL))
            state->issueStatusMsg = "Error: Book not found.";
        else if (b.available_copies <= 0)
            state->issueStatusMsg = "Error: No copies available.";
        else if (!find_user_by_id(user_id, &u, NULL))
            state->issueStatusMsg = "Error: User not found.";
        else
        {
            Transaction t;
            t.id = next_id_generic(TXNS_FILE, sizeof(Transaction));
            t.book_id = book_id;
            t.user_id = user_id;
            t.issue_time = time(NULL);
            t.due_time = t.issue_time + (14 * SECONDS_PER_DAY); // 14 day default
            t.return_time = 0;
            t.fine_paid = 0.0;

            db_save_transaction(&t);
            db_change_book_available(book_id, -1);
            state->issueStatusMsg = "Success! Book issued.";
            memset(state->issueBookIdBuff, 0, 10);
            memset(state->issueUserIdBuff, 0, 10);
        }
    }
}

void DrawScreenAdminReturnBook(GlobalState *state)
{
    GuiWindowBox((Rectangle){0, 0, GetScreenWidth(), GetScreenHeight()}, "Return Book");
    if (GuiButton((Rectangle){20, GetScreenHeight() - 50, 100, 30}, "Back"))
    {
        state->currentScreen = SCREEN_ADMIN_ISSUE_RETURN;
    }

    float y = 50;
    Rectangle bookRect = {100, y, 80, 25};

    if (CheckCollisionPointRec(GetMousePosition(), bookRect) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
        state->returnBookIdEditMode = true;
    else if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
        state->returnBookIdEditMode = false;

    GuiLabel((Rectangle){20, y, 80, 25}, "Book ID:");
    if (GuiTextBox(bookRect, state->returnBookIdBuff, 10, state->returnBookIdEditMode))
        state->returnBookIdEditMode = false;
    y += 40;

    if (state->returnStatusMsg)
    {
        DrawText(state->returnStatusMsg, 20, y, 10, (state->returnStatusMsg[0] == 'S') ? DARKGREEN : MAROON);
    }
    y += 30;

    if (GuiButton((Rectangle){100, y, 100, 30}, "Return"))
    {
        int book_id = atoi(state->returnBookIdBuff);
        Transaction t;
        long pos;
        if (!db_find_active_txn_by_book(book_id, &t, &pos))
        {
            state->returnStatusMsg = "Error: No active issue found for this book.";
        }
        else
        {
            time_t now = time(NULL);
            t.return_time = now;
            double fine = 0.0;
            if (difftime(now, t.due_time) > 0)
            {
                double days_late = difftime(now, t.due_time) / SECONDS_PER_DAY;
                int days = (int)(days_late + 0.9999);
                fine = days * FINE_PER_DAY;
            }
            t.fine_paid = fine;

            db_update_transaction_at_pos(pos, &t);
            db_change_book_available(book_id, +1);

            if (fine > 0)
                sprintf(state->returnMsgBuff, "Success! Returned late. Fine: %.2f", fine);
            else
                sprintf(state->returnMsgBuff, "Success! Returned on time.");
            state->returnStatusMsg = state->returnBookIdBuff; // Re-use buffer for msg

            // Clear buffer after message is shown (next time)
            // This is a small hack. A better way is a separate msg buffer.
            memset(state->returnBookIdBuff, 0, 10);
        }
    }
}

void DrawScreenAdminViewTransactions(GlobalState *state)
{
    GuiWindowBox((Rectangle){0, 0, GetScreenWidth(), GetScreenHeight()}, "View All Transactions");
    if (GuiButton((Rectangle){20, GetScreenHeight() - 50, 100, 30}, "Back"))
    {
        db_free_txn_list(state->txnListCache);
        state->txnListCache = NULL;
        state->txnListCount = 0;
        state->currentScreen = SCREEN_ADMIN_ISSUE_RETURN;
    }

    int listViewHeight = GetScreenHeight() - 100;
    Rectangle panel = {20, 40, GetScreenWidth() - 40, listViewHeight};

    if (state->txnListCount == 0)
    {
        DrawText("No transactions found.", panel.x + 10, panel.y + 10, 20, GRAY);
        return;
    }

    int itemHeight = 20;
    char itemText[256];
    char *listItems[state->txnListCount];
    sprintf(itemText, "%-6s %-6s %-6s %-12s %-12s %-12s %-5s", "TxnID", "BookID", "UserID", "Issued", "Due", "Returned", "Fine");
    // --- (FIX) Removed panel.x + 5 ---
    GuiLabel((Rectangle){panel.x, panel.y + 10, panel.width - 10, itemHeight}, itemText);
    GuiLine((Rectangle){panel.x, panel.y + 30, panel.width, 1}, NULL);

    for (int i = 0; i < state->txnListCount; i++)
    {
        Transaction *t = &state->txnListCache[i];
        char issueBuf[11], dueBuf[11], returnBuf[11];
        strftime(issueBuf, 11, "%Y-%m-%d", localtime(&t->issue_time));
        strftime(dueBuf, 11, "%Y-%m-%d", localtime(&t->due_time));
        if (t->return_time != 0)
            strftime(returnBuf, 11, "%Y-%m-%d", localtime(&t->return_time));
        else
            strcpy(returnBuf, "N/A");

        sprintf(itemText, "%-6d %-6d %-6d %-12s %-12s %-12s %-5.2f",
                t->id, t->book_id, t->user_id, issueBuf, dueBuf, returnBuf, t->fine_paid);
        listItems[i] = strdup(itemText);
    }

    // --- (FIX) listBounds now starts at panel.x ---
    Rectangle listBounds = {panel.x, panel.y + 35, panel.width, panel.height - 35};

    GuiListViewEx(
        listBounds,
        (const char **)listItems,
        state->txnListCount,
        &state->txnListActive, // scrollIndex
        &state->txnListActive, // active
        &state->txnListActive  // focus
    );

    /*
    for (int i = 0; i < state->txnListCount; i++) {
        free(listItems[i]);
    }
    */
}

// --- Report Module Screens ---

// Helper to free report text
void free_report_text(GlobalState *state)
{
    if (state->reportText)
    {
        free(state->reportText);
        state->reportText = NULL;
    }
}

// Helper to append to report text
void append_report(GlobalState *state, const char *line)
{
    if (!state->reportText)
    {
        state->reportText = strdup(line);
    }
    else
    {
        state->reportText = realloc(state->reportText, strlen(state->reportText) + strlen(line) + 1);
        strcat(state->reportText, line);
    }
}

void DrawScreenAdminReports(GlobalState *state)
{
    GuiWindowBox((Rectangle){0, 0, GetScreenWidth(), GetScreenHeight()}, "Reports");
    if (GuiButton((Rectangle){20, GetScreenHeight() - 50, 100, 30}, "Back"))
    {
        state->currentScreen = SCREEN_ADMIN_MENU;
    }

    float y = 40;
    if (GuiButton((Rectangle){20, y, 200, 40}, "Overdue Transactions"))
    {
        state->currentScreen = SCREEN_REPORT_OVERDUE;
        free_report_text(state);

        FILE *f = fopen(TXNS_FILE, "rb");
        if (!f)
        {
            append_report(state, "No transactions on file.\n");
            return;
        }
        Transaction t;
        time_t now = time(NULL);
        int found = 0;
        char line[200];
        append_report(state, "Overdue Transactions:\n\n");
        while (fread(&t, sizeof(Transaction), 1, f) == 1)
        {
            if (t.return_time == 0 && difftime(now, t.due_time) > 0)
            {
                char dueBuf[20];
                strftime(dueBuf, 20, "%Y-%m-%d", localtime(&t.due_time));
                sprintf(line, "Txn %d | Book %d | User %d | Due: %s\n", t.id, t.book_id, t.user_id, dueBuf);
                append_report(state, line);
                found = 1;
            }
        }
        if (!found)
            append_report(state, "No overdue transactions found.\n");
        fclose(f);
    }
    y += 50;
    if (GuiButton((Rectangle){20, y, 200, 40}, "Fines Report"))
    {
        state->currentScreen = SCREEN_REPORT_FINES;
        free_report_text(state);

        FILE *f = fopen(TXNS_FILE, "rb");
        if (!f)
        {
            append_report(state, "No transactions on file.\n");
            return;
        }
        Transaction t;
        double total = 0.0;
        int found = 0;
        char line[200];
        append_report(state, "Fines Report:\n\n");
        while (fread(&t, sizeof(Transaction), 1, f) == 1)
        {
            if (t.fine_paid > 0.0)
            {
                sprintf(line, "Txn %d | User %d | Book %d | Fine: %.2f\n", t.id, t.user_id, t.book_id, t.fine_paid);
                append_report(state, line);
                total += t.fine_paid;
                found = 1;
            }
        }
        if (!found)
            append_report(state, "No fines recorded.\n");
        else
        {
            sprintf(line, "\nTotal Fines: %.2f\n", total);
            append_report(state, line);
        }
        fclose(f);
    }
    y += 50;
    if (GuiButton((Rectangle){20, y, 200, 40}, "User Borrowing History"))
    {
        state->currentScreen = SCREEN_REPORT_USER_HISTORY_PROMPT;
        state->reportStatusMsg = "Enter User ID.";
        memset(state->reportIdBuff, 0, 10);
    }
    y += 50;
    if (GuiButton((Rectangle){20, y, 200, 40}, "Book Transaction History"))
    {
        state->currentScreen = SCREEN_REPORT_BOOK_HISTORY_PROMPT;
        state->reportStatusMsg = "Enter Book ID.";
        memset(state->reportIdBuff, 0, 10);
    }
}

// Generic screen for simple text reports
void DrawScreenReportGeneric(GlobalState *state, const char *title)
{
    GuiWindowBox((Rectangle){0, 0, GetScreenWidth(), GetScreenHeight()}, title);
    if (GuiButton((Rectangle){20, GetScreenHeight() - 50, 100, 30}, "Back"))
    {
        state->currentScreen = SCREEN_ADMIN_REPORTS;
        free_report_text(state);
    }

    Rectangle panel = {20, 40, GetScreenWidth() - 40, GetScreenHeight() - 100};
    Rectangle view;
    // Estimate content height
    Rectangle content = {panel.x, panel.y, panel.width - 20, 1000};
    if (state->reportText)
    {
        // Simple line count * 15px
        int lines = 1;
        for (int i = 0; state->reportText[i]; i++)
            if (state->reportText[i] == '\n')
                lines++;
        content.height = lines * 15;
    }

    GuiScrollPanel(panel, NULL, content, &state->reportScroll, &view);
    BeginScissorMode(view.x, view.y, view.width, view.height);
    GuiLabel((Rectangle){panel.x + 5, panel.y + 5 + state->reportScroll.y, panel.width - 30, content.height},
             state->reportText ? state->reportText : "Loading...");
    EndScissorMode();
}

void DrawScreenReportUserHistoryPrompt(GlobalState *state)
{
    GuiWindowBox((Rectangle){0, 0, GetScreenWidth(), GetScreenHeight()}, "User History Report");
    if (GuiButton((Rectangle){20, GetScreenHeight() - 50, 100, 30}, "Back"))
    {
        state->currentScreen = SCREEN_ADMIN_REPORTS;
    }

    Rectangle idRect = {100, 50, 80, 25};
    if (CheckCollisionPointRec(GetMousePosition(), idRect) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
        state->reportIdEditMode = true;
    else if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
        state->reportIdEditMode = false;

    GuiLabel((Rectangle){20, 50, 80, 25}, "User ID:");
    if (GuiTextBox(idRect, state->reportIdBuff, 10, state->reportIdEditMode))
        state->reportIdEditMode = false;

    if (state->reportStatusMsg)
    {
        DrawText(state->reportStatusMsg, 20, 90, 10, DARKGRAY);
    }

    if (GuiButton((Rectangle){190, 50, 120, 25}, "Generate Report"))
    {
        int id = atoi(state->reportIdBuff);
        User u;
        if (!find_user_by_id(id, &u, NULL))
        {
            state->reportStatusMsg = "Error: User ID not found.";
        }
        else
        {
            db_free_txn_list(state->reportHistoryCache);
            state->reportHistoryCache = db_get_transactions_for_user(id, &state->reportHistoryCount);
            state->currentScreen = SCREEN_REPORT_USER_HISTORY_VIEW;
            state->reportScroll = (Vector2){0, 0};
            state->reportActive = -1;
        }
    }
}

void DrawScreenReportBookHistoryPrompt(GlobalState *state)
{
    GuiWindowBox((Rectangle){0, 0, GetScreenWidth(), GetScreenHeight()}, "Book History Report");
    if (GuiButton((Rectangle){20, GetScreenHeight() - 50, 100, 30}, "Back"))
    {
        state->currentScreen = SCREEN_ADMIN_REPORTS;
    }

    Rectangle idRect = {100, 50, 80, 25};
    if (CheckCollisionPointRec(GetMousePosition(), idRect) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
        state->reportIdEditMode = true;
    else if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
        state->reportIdEditMode = false;

    GuiLabel((Rectangle){20, 50, 80, 25}, "Book ID:");
    if (GuiTextBox(idRect, state->reportIdBuff, 10, state->reportIdEditMode))
        state->reportIdEditMode = false;

    if (state->reportStatusMsg)
    {
        DrawText(state->reportStatusMsg, 20, 90, 10, DARKGRAY);
    }

    if (GuiButton((Rectangle){190, 50, 120, 25}, "Generate Report"))
    {
        int id = atoi(state->reportIdBuff);
        Book b;
        if (!find_book_by_id(id, &b, NULL))
        {
            state->reportStatusMsg = "Error: Book ID not found.";
        }
        else
        {
            db_free_txn_list(state->reportHistoryCache);
            state->reportHistoryCache = db_get_transactions_for_book(id, &state->reportHistoryCount);
            state->currentScreen = SCREEN_REPORT_BOOK_HISTORY_VIEW;
            state->reportScroll = (Vector2){0, 0};
            state->reportActive = -1;
        }
    }
}

// Re-using the transaction view logic for reports
void DrawScreenReportHistoryView(GlobalState *state, const char *title, GameScreen backScreen)
{
    GuiWindowBox((Rectangle){0, 0, GetScreenWidth(), GetScreenHeight()}, title);
    if (GuiButton((Rectangle){20, GetScreenHeight() - 50, 100, 30}, "Back"))
    {
        db_free_txn_list(state->reportHistoryCache);
        state->reportHistoryCache = NULL;
        state->reportHistoryCount = 0;
        state->currentScreen = backScreen;
    }

    int listViewHeight = GetScreenHeight() - 100;
    Rectangle panel = {20, 40, GetScreenWidth() - 40, listViewHeight};

    if (state->reportHistoryCount == 0)
    {
        DrawText("No history found.", panel.x + 10, panel.y + 10, 20, GRAY);
        return;
    }

    int itemHeight = 20;
    char itemText[256];
    char *listItems[state->reportHistoryCount];
    sprintf(itemText, "%-6s %-6s %-6s %-12s %-12s %-12s %-5s", "TxnID", "BookID", "UserID", "Issued", "Due", "Returned", "Fine");
    // --- (FIX) Removed panel.x + 5 ---
    GuiLabel((Rectangle){panel.x, panel.y + 10, panel.width - 10, itemHeight}, itemText);
    GuiLine((Rectangle){panel.x, panel.y + 30, panel.width, 1}, NULL);

    for (int i = 0; i < state->reportHistoryCount; i++)
    {
        Transaction *t = &state->reportHistoryCache[i];
        char issueBuf[11], dueBuf[11], returnBuf[11];
        strftime(issueBuf, 11, "%Y-%m-%d", localtime(&t->issue_time));
        strftime(dueBuf, 11, "%Y-%m-%d", localtime(&t->due_time));
        if (t->return_time != 0)
            strftime(returnBuf, 11, "%Y-%m-%d", localtime(&t->return_time));
        else
            strcpy(returnBuf, "N/A");

        sprintf(itemText, "%-6d %-6d %-6d %-12s %-12s %-12s %-5.2f",
                t->id, t->book_id, t->user_id, issueBuf, dueBuf, returnBuf, t->fine_paid);
        listItems[i] = strdup(itemText);
    }

    // --- (FIX) listBounds now starts at panel.x ---
    Rectangle listBounds = {panel.x, panel.y + 35, panel.width, panel.height - 35};

    GuiListViewEx(
        listBounds,
        (const char **)listItems,
        state->reportHistoryCount,
        &state->reportActive, // scrollIndex
        &state->reportActive, // active
        &state->reportActive  // focus
    );

    /*
    for (int i = 0; i < state->reportHistoryCount; i++) {
        free(listItems[i]);
    }
    */
}

/* ---------- (NEW GUI) Main Function ---------- */

int main(void)
{
    const int screenWidth = 800;
    const int screenHeight = 600;

    InitWindow(screenWidth, screenHeight, "Library Management System");

    // Initialize global state
    GlobalState state = {0};
    state.currentScreen = SCREEN_LOGIN;

    // --- (THE FIX) ---
    // Scan users.dat to see if any admin accounts exist.
    const char *initialLoginMsg = "Please log in."; // Default
    int adminFound = 0;

    FILE *f_check = fopen(USERS_FILE, "rb");
    if (f_check == NULL)
    {
        // File doesn't exist, so no admins.
        adminFound = 0;
    }
    else
    {
        // File exists, scan it for an admin.
        User u;
        while (fread(&u, sizeof(User), 1, f_check) == 1)
        {
            if (strcmp(u.role, "admin") == 0)
            {
                adminFound = 1;
                break; // Found one, no need to check further
            }
        }
        fclose(f_check);
    }

    // Only show the hint if no admins were found
    if (!adminFound)
    {
        state.loginStatusMsg = "Please log in. (Default: admin/admin123)";
    }
    else
    {
        state.loginStatusMsg = "Please log in.";
    }
    // --- (END FIX) ---

    state.addBookCopies = 1;

    SetTargetFPS(60);

    // --- Main Game Loop ---
    while (!WindowShouldClose())
    {

        BeginDrawing();
        ClearBackground(RAYWHITE);

        switch (state.currentScreen)
        {
        case SCREEN_LOGIN:
            DrawScreenLogin(&state);
            break;
        case SCREEN_ADMIN_MENU:
            DrawScreenAdminMenu(&state);
            break;
        case SCREEN_STUDENT_MENU:
            DrawScreenStudentMenu(&state);
            break;

        case SCREEN_ADMIN_BOOKS:
            DrawScreenAdminBooks(&state);
            break;
        case SCREEN_ADMIN_VIEW_BOOKS:
            DrawScreenAdminViewBooks(&state);
            break;
        case SCREEN_ADMIN_ADD_BOOK:
            DrawScreenAdminAddBook(&state);
            break;
        case SCREEN_ADMIN_EDIT_BOOK:
            DrawScreenAdminEditBook(&state);
            break;
        case SCREEN_ADMIN_DELETE_BOOK:
            DrawScreenAdminDeleteBook(&state);
            break;
        case SCREEN_SEARCH_BOOKS:
            DrawScreenSearchBooks(&state);
            break;

        case SCREEN_ADMIN_USERS:
            DrawScreenAdminUsers(&state);
            break;
        case SCREEN_ADMIN_VIEW_USERS:
            DrawScreenAdminViewUsers(&state);
            break;
        case SCREEN_ADMIN_ADD_USER:
            DrawScreenAdminAddUser(&state);
            break;
        case SCREEN_ADMIN_EDIT_USER:
            DrawScreenAdminEditUser(&state);
            break;
        case SCREEN_ADMIN_DELETE_USER:
            DrawScreenAdminDeleteUser(&state);
            break;

        case SCREEN_ADMIN_ISSUE_RETURN:
            DrawScreenAdminIssueReturn(&state);
            break;
        case SCREEN_ADMIN_ISSUE_BOOK:
            DrawScreenAdminIssueBook(&state);
            break;
        case SCREEN_ADMIN_RETURN_BOOK:
            DrawScreenAdminReturnBook(&state);
            break;
        case SCREEN_ADMIN_VIEW_TRANSACTIONS:
            DrawScreenAdminViewTransactions(&state);
            break;

        case SCREEN_ADMIN_REPORTS:
            DrawScreenAdminReports(&state);
            break;
        case SCREEN_REPORT_OVERDUE:
            DrawScreenReportGeneric(&state, "Overdue Report");
            break;
        case SCREEN_REPORT_FINES:
            DrawScreenReportGeneric(&state, "Fines Report");
            break;

        case SCREEN_REPORT_USER_HISTORY_PROMPT:
            DrawScreenReportUserHistoryPrompt(&state);
            break;
        case SCREEN_REPORT_USER_HISTORY_VIEW:
            DrawScreenReportHistoryView(&state, "User History", SCREEN_REPORT_USER_HISTORY_PROMPT);
            break;
        case SCREEN_REPORT_BOOK_HISTORY_PROMPT:
            DrawScreenReportBookHistoryPrompt(&state);
            break;
        case SCREEN_REPORT_BOOK_HISTORY_VIEW:
            DrawScreenReportHistoryView(&state, "Book History", SCREEN_REPORT_BOOK_HISTORY_PROMPT);
            break;

        case SCREEN_STUDENT_MY_HISTORY:
            // Special case: Load data and switch to view
            if (state.lastScreen == SCREEN_STUDENT_MENU)
            { // Only load once
                db_free_txn_list(state.reportHistoryCache);
                state.reportHistoryCache = db_get_transactions_for_user(state.loggedInUser.id, &state.reportHistoryCount);
                state.reportScroll = (Vector2){0, 0};
                state.reportActive = -1;
                state.lastScreen = SCREEN_STUDENT_MY_HISTORY; // Prevent re-load
            }
            DrawScreenReportHistoryView(&state, "My Borrowing History", SCREEN_STUDENT_MENU);
            break;

        default:
            DrawText("Unknown Screen", 10, 10, 20, RED);
            break;
        }

        EndDrawing();
    }

    // --- Cleanup ---
    db_free_book_list(state.bookListCache);
    db_free_user_list(state.userListCache);
    db_free_txn_list(state.txnListCache);
    db_free_book_list(state.searchResults);
    db_free_txn_list(state.reportHistoryCache);
    free_report_text(&state);

    CloseWindow();

    return 0;
}