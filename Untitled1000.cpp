/*
 * bus_ticket_system_refactored.c
 *
 * Refactored from user's original program:
 * - Improved naming and modularity
 * - Added utility input helpers
 * - Use enum for payment status
 * - Avoid platform-dependent system("cls")
 * - Centralized validations
 *
 * Keeps original Vietnamese UI/messages for familiarity.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#define MAX_TRIPS 100
#define MAX_TICKETS 500
#define TICKET_PRICE 150.0

#define ID_SIZE 20
#define NAME_SIZE 50
#define ADDR_SIZE 100
#define PHONE_SIZE 15
#define DATE_SIZE 20
#define INPUT_BUF 256

/* Payment status */
typedef enum {
    PS_CANCELED = -1,
    PS_UNPAID   = 0,
    PS_PAID     = 1,
    PS_LOCKED   = -2
} PaymentStatus;

struct Location {
    char name[NAME_SIZE];
    char address[ADDR_SIZE];
};

struct Trip {
    char tripId[ID_SIZE];
    struct Location departure;
    struct Location destination;
    char date[DATE_SIZE];
    int totalSeats;
    int bookedSeats;
};

struct Passenger {
    char name[NAME_SIZE];
    char phone[PHONE_SIZE];
};

struct Ticket {
    char ticketId[ID_SIZE];
    char tripId[ID_SIZE];
    struct Passenger passenger;
    int seatNumber;
    double price;
    PaymentStatus paymentStatus;
    char date[DATE_SIZE];
};

/* Global storage (simple in-memory DB) */
static struct Trip trips[MAX_TRIPS];
static struct Ticket tickets[MAX_TICKETS];
static int tripCount = 0;
static int ticketCount = 0;

/* ----- Utility functions ----- */

static void remove_newline(char *s) {
    size_t len = strlen(s);
    if (len > 0 && s[len - 1] == '\n') s[len - 1] = '\0';
}

static void trim_spaces(char *s) {
    /* trim trailing */
    int len = (int)strlen(s);
    while (len > 0 && s[len - 1] == ' ') { s[len - 1] = '\0'; len--; }
    /* trim leading */
    int start = 0;
    while (s[start] == ' ') start++;
    if (start > 0) memmove(s, s + start, strlen(s + start) + 1);
}

static int safe_readline(char *buf, size_t size) {
    if (!fgets(buf, (int)size, stdin)) return 0;
    remove_newline(buf);
    trim_spaces(buf);
    return 1;
}

/* Prompt input helpers */
static bool input_string(const char *prompt, char *out, size_t size, bool allow_empty) {
    char buf[INPUT_BUF];
    while (1) {
        if (prompt) printf("%s", prompt);
        if (!safe_readline(buf, sizeof(buf))) return false;
        if (buf[0] == '\0' && !allow_empty) {
            printf("?? Loi: Khong duoc de trong. Vui long nhap lai.\n");
            continue;
        }
        strncpy(out, buf, size - 1);
        out[size - 1] = '\0';
        return true;
    }
}

static bool input_int(const char *prompt, int *out, bool allow_empty, int default_value) {
    char buf[INPUT_BUF];
    if (prompt) printf("%s", prompt);
    if (!safe_readline(buf, sizeof(buf))) return false;
    if (buf[0] == '\0') {
        if (allow_empty) { *out = default_value; return true; }
        return false;
    }
    if (sscanf(buf, "%d", out) == 1) return true;
    return false;
}

static bool input_yesno(const char *prompt) {
    char buf[INPUT_BUF];
    if (prompt) printf("%s", prompt);
    if (!safe_readline(buf, sizeof(buf))) return false;
    return (buf[0] == 'y' || buf[0] == 'Y');
}

/* Date helpers */
static bool is_leap_year(int y) {
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

static int days_in_month(int m, int y) {
    if (m == 1 || m == 3 || m == 5 || m == 7 || m == 8 || m == 10 || m == 12) return 31;
    if (m == 4 || m == 6 || m == 9 || m == 11) return 30;
    if (m == 2) return is_leap_year(y) ? 29 : 28;
    return 0;
}

static bool parse_date(const char *s, int *d, int *m, int *y) {
    if (!s || strlen(s) < 8) return false;
    int dd = 0, mm = 0, yy = 0;
    if (sscanf(s, "%d/%d/%d", &dd, &mm, &yy) != 3) return false;
    *d = dd; *m = mm; *y = yy;
    return true;
}

static bool is_valid_date_str(const char *s) {
    int d, m, y;
    if (!parse_date(s, &d, &m, &y)) return false;
    if (y < 1900 || y > 9999) return false;
    if (m < 1 || m > 12) return false;
    int dim = days_in_month(m, y);
    if (d < 1 || d > dim) return false;
    return true;
}

static int compare_dates(const char *a, const char *b) {
    int da, ma, ya, db, mb, yb;
    if (!parse_date(a, &da, &ma, &ya) || !parse_date(b, &db, &mb, &yb)) {
        return strcmp(a, b);
    }
    if (ya != yb) return (ya < yb) ? -1 : 1;
    if (ma != mb) return (ma < mb) ? -1 : 1;
    if (da != db) return (da < db) ? -1 : 1;
    return 0;
}

static bool date_in_range(const char *d, const char *from, const char *to) {
    if (from && strlen(from) > 0) {
        if (!is_valid_date_str(from) || !is_valid_date_str(d)) return false;
        if (compare_dates(d, from) < 0) return false;
    }
    if (to && strlen(to) > 0) {
        if (!is_valid_date_str(to) || !is_valid_date_str(d)) return false;
        if (compare_dates(d, to) > 0) return false;
    }
    return true;
}

/* Other validations */
static bool is_numeric_phone(const char *s) {
    if (!s) return false;
    int len = (int)strlen(s);
    if (len != 10) return false;
    for (int i = 0; i < len; ++i) if (s[i] < '0' || s[i] > '9') return false;
    return true;
}

/* Find helpers */
static int find_trip_index_by_id(const char *tripId) {
    for (int i = 0; i < tripCount; ++i)
        if (strcmp(trips[i].tripId, tripId) == 0) return i;
    return -1;
}

static int find_ticket_index_by_id(const char *ticketId) {
    for (int i = 0; i < ticketCount; ++i)
        if (strcmp(tickets[i].ticketId, ticketId) == 0) return i;
    return -1;
}

static bool is_seat_taken(const char *tripId, int seatNumber) {
    for (int i = 0; i < ticketCount; ++i) {
        if (strcmp(tickets[i].tripId, tripId) == 0 &&
            tickets[i].seatNumber == seatNumber &&
            tickets[i].paymentStatus != PS_CANCELED) {
            return true;
        }
    }
    return false;
}

static void press_enter_to_continue(void) {
    char tmp[4];
    printf("\n>> Bam ENTER de tiep tuc...");
    if (fgets(tmp, sizeof(tmp), stdin) == NULL) { /* ignore */ }
}

/* Generate ticket id like T001 */
static void generate_ticket_id(char *out, size_t size) {
    snprintf(out, size, "T%03d", ticketCount + 1);
}

/* ----- Feature implementations (refactored) ----- */

static void F01_add_trip(void) {
    printf("\nThem Chuyen Xe Moi\n");
    if (tripCount >= MAX_TRIPS) {
        printf("? Loi: He thong da day, khong the them chuyen xe moi.\n");
        return;
    }

    struct Trip newTrip;
    char buffer[INPUT_BUF];

    /* TripId (unique) */
    while (1) {
        if (!input_string("Nhap ID Chuyen xe (TripId, duy nhat): ", buffer, sizeof(buffer), false)) return;
        if (strlen(buffer) >= ID_SIZE) {
            printf("?? Loi: TripId phai nho hon %d ky tu.\n", ID_SIZE);
            continue;
        }
        if (find_trip_index_by_id(buffer) != -1) {
            printf("?? Loi: TripId nay da ton tai. Vui long nhap ID khac.\n");
            continue;
        }
        strncpy(newTrip.tripId, buffer, ID_SIZE - 1); newTrip.tripId[ID_SIZE - 1] = '\0';
        break;
    }

    /* Departure name & address */
    if (!input_string("Nhap Ten Dia diem Khoi hanh: ", newTrip.departure.name, sizeof(newTrip.departure.name), false)) return;
    if (!input_string("Nhap Dia chi Khoi hanh: ", newTrip.departure.address, sizeof(newTrip.departure.address), false)) return;

    /* Destination name & address */
    if (!input_string("Nhap Ten Dia diem Den: ", newTrip.destination.name, sizeof(newTrip.destination.name), false)) return;
    if (!input_string("Nhap Dia chi Den: ", newTrip.destination.address, sizeof(newTrip.destination.address), false)) return;

    /* Date */
    while (1) {
        if (!input_string("Nhap Ngay Khoi hanh (DD/MM/YYYY): ", newTrip.date, sizeof(newTrip.date), false)) return;
        if (!is_valid_date_str(newTrip.date)) {
            printf("?? Loi: Ngay khong hop le. Hay nhap theo dinh dang DD/MM/YYYY va la ngay hop le.\n");
            continue;
        }
        break;
    }

    /* Total seats */
    while (1) {
        int seats = 0;
        if (!input_int("Nhap Tong so Ghe (TotalSeats > 0): ", &seats, false, 0)) {
            printf("?? Loi doc du lieu. Vui long nhap lai.\n");
            continue;
        }
        if (seats <= 0) {
            printf("?? Loi: Tong so ghe phai lon hon 0.\n");
            continue;
        }
        newTrip.totalSeats = seats;
        break;
    }

    newTrip.bookedSeats = 0;
    trips[tripCount++] = newTrip;

    printf("? Them chuyen xe %s thanh cong. Tong ghe: %d\n", newTrip.tripId, newTrip.totalSeats);
}

static void F02_update_trip(void) {
    printf("\n## ?? Cap Nhat Thong Tin Chuyen Xe ##\n");
    char tripId[ID_SIZE];
    if (!input_string("Nhap ID Chuyen xe can cap nhat: ", tripId, sizeof(tripId), false)) return;

    int idx = find_trip_index_by_id(tripId);
    if (idx == -1) {
        printf("? Loi: TripId **%s** khong ton tai trong he thong.\n", tripId);
        return;
    }

    struct Trip *t = &trips[idx];
    printf("\n--- Thong tin hien tai cua chuyen xe %s ---\n", t->tripId);
    printf("Ngay: %s\n", t->date);
    printf("Khoi hanh: %s | Dia chi: %s\n", t->departure.name, t->departure.address);
    printf("Den: %s | Dia chi: %s\n", t->destination.name, t->destination.address);
    printf("Tong ghe: %d | Ghe da dat: %d\n", t->totalSeats, t->bookedSeats);
    printf("------------------------------------------\n");

    char buf[INPUT_BUF];

    /* Each input allows empty to keep existing value */
    printf("Nhap Ngay Khoi hanh MOI (DD/MM/YYYY, Enter de giu nguyen: %s): ", t->date);
    if (safe_readline(buf, sizeof(buf)) && buf[0] != '\0') {
        if (is_valid_date_str(buf)) strncpy(t->date, buf, DATE_SIZE-1);
        else printf("?? Ngay khong hop le. Giu nguyen.\n");
    }

    printf("Nhap Ten Dia diem Khoi hanh MOI (Enter de giu nguyen: %s): ", t->departure.name);
    if (safe_readline(buf, sizeof(buf)) && buf[0] != '\0') strncpy(t->departure.name, buf, NAME_SIZE-1);

    printf("Nhap Dia chi Khoi hanh MOI (Enter de giu nguyen: %s): ", t->departure.address);
    if (safe_readline(buf, sizeof(buf)) && buf[0] != '\0') strncpy(t->departure.address, buf, ADDR_SIZE-1);

    printf("Nhap Ten Dia diem Den MOI (Enter de giu nguyen: %s): ", t->destination.name);
    if (safe_readline(buf, sizeof(buf)) && buf[0] != '\0') strncpy(t->destination.name, buf, NAME_SIZE-1);

    printf("Nhap Dia chi Den MOI (Enter de giu nguyen: %s): ", t->destination.address);
    if (safe_readline(buf, sizeof(buf)) && buf[0] != '\0') strncpy(t->destination.address, buf, ADDR_SIZE-1);

    printf("Nhap Tong so Ghe MOI (TotalSeats, Enter de giu nguyen: %d): ", t->totalSeats);
    if (safe_readline(buf, sizeof(buf)) && buf[0] != '\0') {
        int newTotal;
        if (sscanf(buf, "%d", &newTotal) == 1 && newTotal > 0) {
            if (newTotal >= t->bookedSeats) t->totalSeats = newTotal;
            else printf("?? Loi: Tong so ghe moi (%d) nho hon so ghe da dat (%d). Giu nguyen.\n", newTotal, t->bookedSeats);
        } else {
            printf("?? Gia tri nhap khong hop le. Giu nguyen.\n");
        }
    }

    printf("? Cap nhat chuyen xe **%s** thanh cong.\n", t->tripId);
}

static void F03_book_ticket(void) {
    printf("\n## ?? Dat Ve Xe Khach ##\n");
    if (ticketCount >= MAX_TICKETS) {
        printf("? Loi: He thong ve da day, khong the dat them ve.\n");
        return;
    }

    char tripId[ID_SIZE];
    if (!input_string("Nhap ID Chuyen xe muon dat: ", tripId, sizeof(tripId), false)) return;
    int tindex = find_trip_index_by_id(tripId);
    if (tindex == -1) {
        printf("? Loi: TripId **%s** khong ton tai.\n", tripId);
        return;
    }

    struct Trip *trip = &trips[tindex];
    if (trip->bookedSeats >= trip->totalSeats) {
        printf("? Loi: Chuyen xe **%s** da het ve.\n", tripId);
        return;
    }

    struct Ticket newTicket;
    generate_ticket_id(newTicket.ticketId, sizeof(newTicket.ticketId));
    strncpy(newTicket.tripId, tripId, sizeof(newTicket.tripId)-1);

    /* Passenger name */
    if (!input_string("Nhap Ten Hanh khach: ", newTicket.passenger.name, sizeof(newTicket.passenger.name), false)) return;

    /* Phone */
    while (1) {
        if (!input_string("Nhap So dien thoai (chi nhap chu so, phai 10 chu so): ",
                          newTicket.passenger.phone, sizeof(newTicket.passenger.phone), false)) return;
        if (!is_numeric_phone(newTicket.passenger.phone)) {
            printf("?? Loi: So dien thoai khong hop le. Phai chua CHINH XAC 10 chu so. Vui long nhap lai.\n");
            continue;
        }
        break;
    }

    printf("?? Con **%d** ghe trong (Tong: %d).\n", trip->totalSeats - trip->bookedSeats, trip->totalSeats);

    /* Seat number */
    while (1) {
        int seat = 0;
        char buf[INPUT_BUF];
        printf("Nhap So ghe muon dat (1 - %d): ", trip->totalSeats);
        if (!safe_readline(buf, sizeof(buf))) return;
        if (sscanf(buf, "%d", &seat) != 1) {
            printf("?? Loi: Gia tri nhap khong hop le. Vui long nhap so nguyen.\n");
            continue;
        }
        if (seat < 1 || seat > trip->totalSeats) {
            printf("?? Loi: So ghe khong hop le. Vui long nhap lai.\n");
            continue;
        }
        if (is_seat_taken(tripId, seat)) {
            printf("?? Loi: Ghe so %d da co nguoi dat/thanh toan/bi khoa. Vui long chon ghe khac.\n", seat);
            continue;
        }
        newTicket.seatNumber = seat;
        break;
    }

    newTicket.price = TICKET_PRICE;
    newTicket.paymentStatus = PS_UNPAID;

    /* Booking date */
    while (1) {
        if (!input_string("Nhap Ngay dat ve (DD/MM/YYYY): ", newTicket.date, sizeof(newTicket.date), false)) return;
        if (!is_valid_date_str(newTicket.date)) {
            printf("?? Loi: Ngay dat ve khong hop le. Hay nhap DD/MM/YYYY.\n");
            continue;
        }
        break;
    }

    tickets[ticketCount++] = newTicket;
    trip->bookedSeats++;

    printf("? Dat ve **%s** (Ghe: %d) cho chuyen xe **%s** thanh cong!\n",
           newTicket.ticketId, newTicket.seatNumber, newTicket.tripId);
    printf("Gia ve: %.2lf VND. Trang thai: **CHUA THANH TOAN**. Vui long thanh toan (F06) de xac nhan.\n", newTicket.price);
}

static void F04_check_ticket_status(void) {
    printf("\n## ?? Kiem Tra Tinh Trang Ve ##\n");
    char ticketId[ID_SIZE];
    if (!input_string("Nhap ID Ve can kiem tra: ", ticketId, sizeof(ticketId), false)) return;

    int idx = find_ticket_index_by_id(ticketId);
    if (idx == -1) {
        printf("? Loi: TicketId **%s** khong ton tai trong he thong.\n", ticketId);
        return;
    }

    struct Ticket *t = &tickets[idx];
    int tripIndex = find_trip_index_by_id(t->tripId);
    struct Trip *trip = (tripIndex != -1) ? &trips[tripIndex] : NULL;

    printf("\n--- Thong tin Ve **%s** ---\n", t->ticketId);
    printf("Hanh khach: %s (SDT: %s)\n", t->passenger.name, t->passenger.phone);
    printf("So ghe: **%d**\n", t->seatNumber);
    printf("Gia ve: %.2lf VND\n", t->price);
    printf("Ngay dat: %s\n", t->date);
    printf("Chuyen xe: %s", t->tripId);
    if (trip) printf(" (Tu %s den %s, Ngay: %s)", trip->departure.name, trip->destination.name, trip->date);
    printf("\n");
    printf("Trang thai Thanh toan: ");
    switch (t->paymentStatus) {
        case PS_UNPAID:  printf("?? **CHUA THANH TOAN**\n"); break;
        case PS_PAID:    printf("?? **DA THANH TOAN** (Khong the huy)\n"); break;
        case PS_CANCELED:printf("? **DA HUY**\n"); break;
        case PS_LOCKED:  printf("?? **DA KHOA** (Khong the thanh toan)\n"); break;
        default:         printf("? Khong xac dinh\n"); break;
    }
    printf("-----------------------------------\n");
}

static void F05_list_trips(int pageNumber, int pageSize) {
    if (pageSize <= 0) pageSize = 5;
    if (pageNumber <= 0) pageNumber = 1;

    printf("\n## ?? Danh Sach Chuyen Xe (List Trips) ##\n");
    if (tripCount == 0) { printf("? He thong chua co chuyen xe nao de hien thi.\n"); return; }

    int totalPages = (tripCount + pageSize - 1) / pageSize;
    if (pageNumber > totalPages) { printf("? Loi: So trang khong hop le. Tong so trang = %d\n", totalPages); return; }

    int currentPage = pageNumber;
    char input[32];

    while (1) {
        int start = (currentPage - 1) * pageSize;
        int end = start + pageSize; if (end > tripCount) end = tripCount;

        printf("\n--- Trang %d/%d ---\n", currentPage, totalPages);
        printf("+----------------------+------------------------+------------------------+------------+------------+-----------+\n");
        printf("| %-20s | %-22s | %-22s | %-10s | %-10s | %-9s |\n",
               "TripId", "Khoi Hanh", "Diem Den", "Ngay", "Tong Ghe", "Da Dat");
        printf("+----------------------+------------------------+------------------------+------------+------------+-----------+\n");

        for (int i = start; i < end; i++) {
            struct Trip t = trips[i];
            printf("| %-20s | %-22s | %-22s | %-10s | %-10d | %-9d |\n",
                   t.tripId, t.departure.name, t.destination.name, t.date, t.totalSeats, t.bookedSeats);
        }
        printf("+----------------------+------------------------+------------------------+------------+------------+-----------+\n");

        printf("\n[HDSD] Nhap '-1' de ve trang truoc, '+1' de den trang sau, so trang (1-%d) de nhay den trang, '0' de thoat.\n", totalPages);
        printf("Nhap lua chon: ");
        if (!safe_readline(input, sizeof(input))) { printf("\n? Loi doc du lieu. Thoat.\n"); return; }

        if (strcmp(input, "+1") == 0) {
            if (currentPage < totalPages) currentPage++; else printf("?? Dang o trang cuoi.\n");
            continue;
        } else if (strcmp(input, "-1") == 0) {
            if (currentPage > 1) currentPage--; else printf("?? Dang o trang dau.\n");
            continue;
        } else if (strcmp(input, "0") == 0) {
            return;
        } else {
            bool isNumber = true;
            for (size_t i = 0; i < strlen(input); ++i) {
                if (!(input[i] >= '0' && input[i] <= '9')) { isNumber = false; break; }
            }
            if (!isNumber) { printf("?? Lua chon khong hop le. Vui long nhap -1, +1, so trang hoac 0.\n"); continue; }
            int requested = atoi(input);
            if (requested >= 1 && requested <= totalPages) { currentPage = requested; continue; }
            else { printf("?? Loi: So trang %d khong ton tai. Vui long chon lai.\n", requested); continue; }
        }
    }
}

static void F06_pay_ticket(void) {
    printf("\n## ?? Thanh Toan Ve ##\n");
    char ticketId[ID_SIZE];
    if (!input_string("Nhap ID Ve can thanh toan: ", ticketId, sizeof(ticketId), false)) return;

    int idx = find_ticket_index_by_id(ticketId);
    if (idx == -1) { printf("? Loi: TicketId **%s** khong ton tai.\n", ticketId); return; }

    struct Ticket *t = &tickets[idx];
    if (t->paymentStatus == PS_CANCELED) { printf("? Loi: Ve **%s** da **HUY**. Khong the thanh toan.\n", t->ticketId); return; }
    if (t->paymentStatus == PS_LOCKED)   { printf("? Loi: Ve **%s** da **KHOA**. Khong the thanh toan.\n", t->ticketId); return; }
    if (t->paymentStatus == PS_PAID)     { printf("?? Ve **%s** da **DA THANH TOAN** truoc do.\n", t->ticketId); return; }

    char buf[INPUT_BUF];
    printf("?? Xac nhan thanh toan cho ve **%s** (Gia: %.2lf VND)? (y/n): ", t->ticketId, t->price);
    if (!safe_readline(buf, sizeof(buf))) { printf("?? Huy bo thanh toan do loi doc du lieu.\n"); return; }
    if (buf[0] == 'y' || buf[0] == 'Y') {
        t->paymentStatus = PS_PAID;
        printf("? Thanh toan ve **%s** thanh cong! Trang thai: **DA THANH TOAN**.\n", t->ticketId);
    } else {
        printf("?? Huy bo thanh toan cho ve **%s**.\n", t->ticketId);
    }
}

static void F07_manage_ticket_status(void) {
    printf("\n## ?? Quan Ly Trang Thai Ve (Khoa/Huy) ##\n");
    char ticketId[ID_SIZE];
    if (!input_string("Nhap ID Ve can quan ly trang thai: ", ticketId, sizeof(ticketId), false)) return;

    int idx = find_ticket_index_by_id(ticketId);
    if (idx == -1) { printf("? Loi: TicketId **%s** khong ton tai.\n", ticketId); return; }

    struct Ticket *t = &tickets[idx];

    if (t->paymentStatus == PS_CANCELED) { printf("? Loi: Ve **%s** da **HUY**. Khong the thao tac them.\n", t->ticketId); return; }
    if (t->paymentStatus == PS_LOCKED)   { printf("? Loi: Ve **%s** da **KHOA**. Khong the thao tac them.\n", t->ticketId); return; }
    if (t->paymentStatus == PS_PAID)     printf("?? Ve **%s** da **THANH TOAN**. Chi co the **KHOA**, khong the **HUY**.\n", t->ticketId);

    printf("\nChon thao tac cho ve **%s** (Trang thai hien tai: %s):\n",
           t->ticketId,
           (t->paymentStatus == PS_UNPAID) ? "CHUA THANH TOAN" : "DA THANH TOAN");
    printf("1. Khoa Ve (Vo hieu hoa, khong cho thanh toan)\n");
    printf("2. Huy Ve (Chi ap dung voi ve chua thanh toan, giai phong ghe)\n");
    printf("0. Quay lai\n");
    printf("Lua chon: ");

    char buf[INPUT_BUF];
    if (!safe_readline(buf, sizeof(buf))) return;
    int choice = -1;
    if (sscanf(buf, "%d", &choice) != 1) return;

    switch (choice) {
        case 1:
            t->paymentStatus = PS_LOCKED;
            printf("?? Khoa ve **%s** thanh cong. Ve nay khong the thanh toan.\n", t->ticketId);
            break;
        case 2:
            if (t->paymentStatus == PS_PAID) {
                printf("? Loi: Ve **%s** da **THANH TOAN**. Khong the HUY.\n", t->ticketId);
            } else if (t->paymentStatus == PS_UNPAID) {
                t->paymentStatus = PS_CANCELED;
                int tripIndex = find_trip_index_by_id(t->tripId);
                if (tripIndex != -1) trips[tripIndex].bookedSeats--;
                printf("? Huy ve **%s** thanh cong. Ghe da duoc giai phong.\n", t->ticketId);
            }
            break;
        case 0:
            printf("Quay lai menu chinh.\n");
            break;
        default:
            printf("Lua chon khong hop le.\n");
            break;
    }
}

static void F08_generate_report(void) {
    printf("\n## ?? Bao Cao Thong Ke & Doanh Thu (Revenue & Ticket Statistics Report) ##\n");

    char fromDate[DATE_SIZE] = "";
    char toDate[DATE_SIZE] = "";
    char buf[INPUT_BUF];
    int type = 0;

    printf("Nhap fromDate (DD/MM/YYYY) (Enter de bo qua): ");
    safe_readline(fromDate, sizeof(fromDate));
    if (strlen(fromDate) > 0 && !is_valid_date_str(fromDate)) { printf("?? Loi: fromDate khong hop le.\n"); return; }

    printf("Nhap toDate (DD/MM/YYYY) (Enter de bo qua): ");
    safe_readline(toDate, sizeof(toDate));
    if (strlen(toDate) > 0 && !is_valid_date_str(toDate)) { printf("?? Loi: toDate khong hop le.\n"); return; }

    if (strlen(fromDate) > 0 && strlen(toDate) > 0 && compare_dates(fromDate, toDate) > 0) {
        printf("?? Loi: fromDate phai nho hon hoac bang toDate.\n"); return;
    }

    printf("Chon kieu bao cao (1=Tong doanh thu, 2=Thong ke theo chuyen xe, 3=Thong ke tong hop trong khoang thoi gian): ");
    if (!safe_readline(buf, sizeof(buf))) { printf("?? Loi doc type.\n"); return; }
    if (sscanf(buf, "%d", &type) != 1 || type < 1 || type > 3) { printf("?? Loi: Type khong hop le.\n"); return; }

    if (type == 1) {
        double totalRevenue = 0.0;
        int paidCount = 0;
        for (int i = 0; i < ticketCount; ++i) {
            struct Ticket *t = &tickets[i];
            if (t->paymentStatus == PS_PAID && ((strlen(fromDate) == 0 && strlen(toDate) == 0) || date_in_range(t->date, fromDate, toDate))) {
                totalRevenue += t->price; paidCount++;
            }
        }
        printf("\n--- Tong doanh thu ---\n");
        printf("Tong so ve da thanh toan (trong khoang loc): %d\n", paidCount);
        printf("Tong doanh thu (VND): %.2lf\n", totalRevenue);
        return;
    }

    if (type == 2) {
        printf("\n--- Thong ke theo chuyen xe ---\n");
        printf("+----------------------+------------+------------+------------+--------------------+\n");
        printf("| %-20s | %-10s | %-10s | %-10s | %-18s |\n", "TripId", "Da Dat", "Da TT", "Da Huy", "Doanh Thu (VND)");
        printf("+----------------------+------------+------------+------------+--------------------+\n");
        double grandTotalRevenue = 0.0;
        int anyShown = 0;
        for (int i = 0; i < tripCount; ++i) {
            struct Trip *tr = &trips[i];
            int countBooked = 0, countPaid = 0, countCanceled = 0;
            double tripRevenue = 0.0;
            for (int j = 0; j < ticketCount; ++j) {
                struct Ticket *tk = &tickets[j];
                if (strcmp(tk->tripId, tr->tripId) != 0) continue;
                if (strlen(fromDate) > 0 || strlen(toDate) > 0) {
                    if (!date_in_range(tk->date, fromDate, toDate)) continue;
                }
                if (tk->paymentStatus >= 0 || tk->paymentStatus == PS_LOCKED) countBooked++;
                if (tk->paymentStatus == PS_PAID) { countPaid++; tripRevenue += tk->price; }
                else if (tk->paymentStatus == PS_CANCELED) countCanceled++;
            }
            if (countBooked > 0 || countPaid > 0 || countCanceled > 0) {
                anyShown = 1;
                grandTotalRevenue += tripRevenue;
                printf("| %-20s | %-10d | %-10d | %-10d | %-18.2lf |\n",
                       tr->tripId, countBooked, countPaid, countCanceled, tripRevenue);
            }
        }
        if (!anyShown) printf("| %-20s | %-10s | %-10s | %-10s | %-18s |\n", "Khong co chuyen xe", "-", "-", "-", "-");
        printf("+----------------------+------------+------------+------------+--------------------+\n");
        printf("| %-20s | %-10s | %-10s | %-10s | %-18.2lf |\n", "TONG KET", "", "", "", grandTotalRevenue);
        printf("+----------------------+------------+------------+------------+--------------------+\n");
        return;
    }

    if (type == 3) {
        int totalBooked = 0, totalPaid = 0, totalCanceled = 0;
        double totalRevenue = 0.0;
        for (int i = 0; i < ticketCount; ++i) {
            struct Ticket *t = &tickets[i];
            if (strlen(fromDate) > 0 || strlen(toDate) > 0) {
                if (!date_in_range(t->date, fromDate, toDate)) continue;
            }
            if (t->paymentStatus >= 0 || t->paymentStatus == PS_LOCKED) totalBooked++;
            if (t->paymentStatus == PS_PAID) { totalPaid++; totalRevenue += t->price; }
            else if (t->paymentStatus == PS_CANCELED) totalCanceled++;
        }
        printf("\n--- Thong ke tong hop trong khoang thoi gian ---\n");
        if (strlen(fromDate) > 0 || strlen(toDate) > 0) printf("Loc theo: fromDate='%s' toDate='%s'\n", fromDate, toDate);
        else printf("Khong loc theo ngay (tat ca du lieu)\n");
        printf("So ve da dat: %d\n", totalBooked);
        printf("So ve da thanh toan: %d\n", totalPaid);
        printf("So ve da huy: %d\n", totalCanceled);
        printf("Tong doanh thu (VND): %.2lf\n", totalRevenue);
        return;
    }
}

/* Menu */
static void menu(void) {
    printf("\n================================================\n");
    printf("|       HE THONG QUAN LY VE XE KHACH           |\n");
    printf("================================================\n");
    printf("|1 : Them chuyen xe moi                        |\n");
    printf("|2 : Cap nhat thong tin chuyen xe              |\n");
    printf("|3 : Dat ve                                    |\n");
    printf("|4 : Kiem tra tinh trang ve                    |\n");
    printf("|5 : Liet ke chuyen xe                         |\n");
    printf("|6 : Thanh toan ve                             |\n");
    printf("|7 : Quan ly trang thai ve (Khoa, Huy)         |\n");
    printf("|8 : Bao cao thong ke & doanh thu              |\n");
    printf("|0 : Thoat                                     |\n");
    printf("------------------------------------------------\n");
    printf("Nhap lua chon cua ban: ");
}

/* Sample seed data */
static void init_sample_data(void) {
    /* Trips */
    strcpy(trips[0].tripId, "HN-SG-001");
    strcpy(trips[0].departure.name, "Ha Noi");
    strcpy(trips[0].destination.name, "Sai Gon");
    strcpy(trips[0].date, "20/12/2025");
    trips[0].totalSeats = 40;
    trips[0].bookedSeats = 2;

    strcpy(trips[1].tripId, "HCM-DN-002");
    strcpy(trips[1].departure.name, "HCM");
    strcpy(trips[1].destination.name, "Da Nang");
    strcpy(trips[1].date, "21/12/2025");
    strcpy(trips[1].departure.address, "50 C.Dien Bien Phu");
    strcpy(trips[1].destination.address, "100 P.Nguyen Van Linh");
    trips[1].totalSeats = 30;
    trips[1].bookedSeats = 0;

    strcpy(trips[2].tripId, "DN-HN-003");
    strcpy(trips[2].departure.name, "Da Nang");
    strcpy(trips[2].destination.name, "Ha Noi");
    strcpy(trips[2].date, "22/12/2025");
    strcpy(trips[2].departure.address, "200 QL1A");
    strcpy(trips[2].destination.address, "300 P.Giai Phong");
    trips[2].totalSeats = 35;
    trips[2].bookedSeats = 1;

    strcpy(trips[3].tripId, "SG-VT-004");
    strcpy(trips[3].departure.name, "Sai Gon");
    strcpy(trips[3].destination.name, "Vung Tau");
    strcpy(trips[3].date, "23/12/2025");
    strcpy(trips[3].departure.address, "789 P.Nguyen Hue");
    strcpy(trips[3].destination.address, "1 P.Thuy Van");
    trips[3].totalSeats = 25;
    trips[3].bookedSeats = 0;

    strcpy(trips[4].tripId, "CT-KG-005");
    strcpy(trips[4].departure.name, "Can Tho");
    strcpy(trips[4].destination.name, "Kien Giang");
    strcpy(trips[4].date, "24/12/2025");
    strcpy(trips[4].departure.address, "90 P.Mau Than");
    strcpy(trips[4].destination.address, "12 C.30 Thang 4");
    trips[4].totalSeats = 28;
    trips[4].bookedSeats = 0;

    strcpy(trips[5].tripId, "NA-QB-006");
    strcpy(trips[5].departure.name, "Nghe An");
    strcpy(trips[5].destination.name, "Quang Binh");
    strcpy(trips[5].date, "25/12/2025");
    strcpy(trips[5].departure.address, "A QL1A");
    strcpy(trips[5].destination.address, "B QL1A");
    trips[5].totalSeats = 20;
    trips[5].bookedSeats = 0;

    tripCount = 6;

    /* Tickets */
    strcpy(tickets[0].ticketId, "T001");
    strcpy(tickets[0].tripId, "HN-SG-001");
    strcpy(tickets[0].passenger.name, "NGUYEN LE LINH CHI");
    strcpy(tickets[0].passenger.phone, "0918865983");
    tickets[0].seatNumber = 10;
    tickets[0].price = TICKET_PRICE;
    tickets[0].paymentStatus = PS_PAID;
    strcpy(tickets[0].date, "10/12/2025");

    strcpy(tickets[1].ticketId, "T002");
    strcpy(tickets[1].tripId, "HN-SG-001");
    strcpy(tickets[1].passenger.name, "VU MINH DUC");
    strcpy(tickets[1].passenger.phone, "0979284767");
    tickets[1].seatNumber = 12;
    tickets[1].price = TICKET_PRICE;
    tickets[1].paymentStatus = PS_UNPAID;
    strcpy(tickets[1].date, "11/12/2025");

    ticketCount = 2;
}

/* ----- main ----- */
int main(void) {
    init_sample_data();

    int choice = -1;
    char input[INPUT_BUF];

    do {
        menu();
        if (!safe_readline(input, sizeof(input))) {
            printf("? Lua chon khong hop le. Vui long nhap lai.\n"); choice = -1; continue;
        }
        if (sscanf(input, "%d", &choice) != 1) {
            printf("? Lua chon khong hop le. Vui long nhap so.\n"); choice = -1; continue;
        }

        switch (choice) {
            case 1: F01_add_trip(); break;
            case 2: F02_update_trip(); break;
            case 3: F03_book_ticket(); break;
            case 4: F04_check_ticket_status(); break;
            case 5: F05_list_trips(1, 5); break;
            case 6: F06_pay_ticket(); break;
            case 7: F07_manage_ticket_status(); break;
            case 8: F08_generate_report(); break;
            case 0: printf("\n?? Cam on ban da su dung he thong. Hen gap lai!\n"); break;
            default: printf("? Chuc nang khong ton tai. Vui long chon lai.\n"); break;
        }

        if (choice != 0) press_enter_to_continue();
    } while (choice != 0);

    return 0;
}
