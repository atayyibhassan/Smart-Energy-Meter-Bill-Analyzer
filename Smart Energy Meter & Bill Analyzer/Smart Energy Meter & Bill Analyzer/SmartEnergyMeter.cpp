#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <iomanip>

using namespace std;

const int DAYS = 30;
const int HOURS = 24;
const int MAX_READINGS = 800;
const int MAX_SLABS = 10;
const int MAX_APPLIANCES = 20;

// -------------------- STRUCTURES --------------------
struct Reading {
    int day;
    int hour;
    double kWh;
    double voltage;
};

struct Slab {
    double minUnit;
    double maxUnit;
    double rate;
};

struct Appliance {
    string name;
    double powerKW;
    int startHour;
    int endHour;
    double probOn;
};

// -------------------- HELPER FUNCTIONS (USING POINTERS) --------------------
// Swap two doubles using pointers (for sorting)
void swapDouble(double* a, double* b) {
    double temp = *a;
    *a = *b;
    *b = temp;
}

// Sort a copy of an array using simple Bubble Sort (pointer parameter)
void sortArray(double* arr, int size) {
    for (int i = 0; i < size - 1; i++) {
        for (int j = 0; j < size - i - 1; j++) {
            if (*(arr + j) > *(arr + j + 1)) {
                swapDouble(arr + j, arr + j + 1);
            }
        }
    }
}

double calculateMean(const double* arr, int size) {
    double sum = 0.0;
    for (int i = 0; i < size; i++) {
        sum += *(arr + i);
    }
    return sum / size;
}

double calculateMedian(const double* arr, int size) {
    double temp[720];
    for (int i = 0; i < size; i++) {
        temp[i] = *(arr + i);
    }
    sortArray(temp, size);
    if (size % 2 == 0) {
        return (temp[size / 2 - 1] + temp[size / 2]) / 2.0;
    }
    return temp[size / 2];
}

double calculateStdDev(const double* arr, int size, double mean) {
    double sumSq = 0.0;
    for (int i = 0; i < size; i++) {
        double diff = *(arr + i) - mean;
        sumSq += diff * diff;
    }
    return sqrt(sumSq / size);
}

// -------------------- OOP CLASS --------------------
class EnergyAnalyzer {
private:
    Reading records[MAX_READINGS];
    int recordCount;

    double usage[DAYS][HOURS];
    double volt[DAYS][HOURS];
    bool dataLoaded;

    // Cleaning counters
    int duplicatesRemoved;
    int negativesFixed;
    int outagesFixed;

    // Tariff parameters (loaded from tariff.txt)
    Slab slabs[MAX_SLABS];
    int slabCount;
    int peakStartHour;
    int peakEndHour;
    double peakSurcharge;
    double fixedCharge;
    double gstPercent;
    double dutyPercent;
    double tvFee;
    double loadLimitKWh;

    // Appliance list for simulation
    Appliance appliances[MAX_APPLIANCES];
    int applianceCount;

    // Helper: compute average of valid neighboring hours
    double neighborAverage(int dayIdx, int hourIdx, const bool valid[DAYS][HOURS]) {
        int current = dayIdx * HOURS + hourIdx;
        double sum = 0.0;
        int count = 0;

        // Check previous valid hour
        for (int i = current - 1; i >= 0; i--) {
            int d = i / HOURS;
            int h = i % HOURS;
            if (valid[d][h]) {
                sum += usage[d][h];
                count++;
                break;
            }
        }
        // Check next valid hour
        for (int i = current + 1; i < DAYS * HOURS; i++) {
            int d = i / HOURS;
            int h = i % HOURS;
            if (valid[d][h]) {
                sum += usage[d][h];
                count++;
                break;
            }
        }
        return (count > 0) ? (sum / count) : 0.0;
    }

    // Calculate slab charges incrementally on total units
    double computeSlabCharge(double totalUnits) {
        double remaining = totalUnits;
        double charge = 0.0;

        for (int i = 0; i < slabCount && remaining > 0; i++) {
            double slabWidth = slabs[i].maxUnit - slabs[i].minUnit + 1.0;
            if (slabs[i].maxUnit >= 99999) {
                charge += remaining * slabs[i].rate;
                remaining = 0;
            } else {
                double used = (remaining < slabWidth) ? remaining : slabWidth;
                charge += used * slabs[i].rate;
                remaining -= used;
            }
        }
        return charge;
    }

    void computeDailyTotals(double* dailyTotals) {
        for (int d = 0; d < DAYS; d++) {
            double sum = 0.0;
            for (int h = 0; h < HOURS; h++) {
                sum += usage[d][h];
            }
            *(dailyTotals + d) = sum;
        }
    }

public:
    EnergyAnalyzer() {
        recordCount = 0;
        dataLoaded = false;
        duplicatesRemoved = 0;
        negativesFixed = 0;
        outagesFixed = 0;
        slabCount = 0;
        applianceCount = 0;

        peakStartHour = 18;
        peakEndHour = 21;
        peakSurcharge = 6.0;
        fixedCharge = 200.0;
        gstPercent = 18.0;
        dutyPercent = 1.5;
        tvFee = 35.0;
        loadLimitKWh = 2.5;

        for (int d = 0; d < DAYS; d++) {
            for (int h = 0; h < HOURS; h++) {
                usage[d][h] = 0.0;
                volt[d][h] = 225.0;
            }
        }
    }

    // Load tariff rules from tariff.txt
    bool loadTariff(const string& filename) {
        ifstream fin(filename.c_str());
        if (!fin.is_open()) {
            cout << "  [ERROR] Could not open " << filename << endl;
            return false;
        }

        slabCount = 0;
        string keyword;
        while (fin >> keyword) {
            if (keyword == "SLAB") {
                fin >> slabs[slabCount].minUnit >> slabs[slabCount].maxUnit >> slabs[slabCount].rate;
                slabCount++;
            } else if (keyword == "PEAK_HOURS") {
                fin >> peakStartHour >> peakEndHour;
            } else if (keyword == "PEAK_SURCHARGE") {
                fin >> peakSurcharge;
            } else if (keyword == "FIXED_CHARGE") {
                fin >> fixedCharge;
            } else if (keyword == "GST_PERCENT") {
                fin >> gstPercent;
            } else if (keyword == "ELECTRICITY_DUTY_PERCENT") {
                fin >> dutyPercent;
            } else if (keyword == "TV_FEE") {
                fin >> tvFee;
            } else if (keyword == "LOAD_LIMIT_KWH") {
                fin >> loadLimitKWh;
            }
        }
        fin.close();
        return true;
    }

    // Load appliances.csv for the probability simulation
    bool loadAppliances(const string& filename) {
        ifstream fin(filename.c_str());
        if (!fin.is_open()) {
            cout << "  [ERROR] Could not open " << filename << endl;
            return false;
        }

        applianceCount = 0;
        string line;
        getline(fin, line); // Skip header row

        while (getline(fin, line) && applianceCount < MAX_APPLIANCES) {
            if (line.empty()) continue;
            stringstream ss(line);
            string field;

            getline(ss, appliances[applianceCount].name, ',');
            getline(ss, field, ',');
            appliances[applianceCount].powerKW = atof(field.c_str());
            getline(ss, field, ',');
            appliances[applianceCount].startHour = atoi(field.c_str());
            getline(ss, field, ',');
            appliances[applianceCount].endHour = atoi(field.c_str());
            getline(ss, field, ',');
            appliances[applianceCount].probOn = atof(field.c_str());

            applianceCount++;
        }
        fin.close();
        return true;
    }

    // [1] Load & clean meter_readings_raw.csv
    void loadMeterData(const string& filename) {
        ifstream fin(filename.c_str());
        if (!fin.is_open()) {
            cout << "\n  [ERROR] Could not open " << filename << ".\n";
            return;
        }

        bool seen[DAYS][HOURS];
        bool valid[DAYS][HOURS];
        for (int d = 0; d < DAYS; d++) {
            for (int h = 0; h < HOURS; h++) {
                seen[d][h] = false;
                valid[d][h] = false;
                usage[d][h] = 0.0;
                volt[d][h] = 0.0;
            }
        }

        recordCount = 0;
        duplicatesRemoved = 0;
        negativesFixed = 0;
        outagesFixed = 0;

        string line;
        getline(fin, line); // Skip header row

        int totalRows = 0;
        while (getline(fin, line)) {
            if (line.empty()) continue;
            stringstream ss(line);
            string field;

            int day, hour;
            double kwh, v;

            getline(ss, field, ','); day = atoi(field.c_str());
            getline(ss, field, ','); hour = atoi(field.c_str());
            getline(ss, field, ','); kwh = atof(field.c_str());
            getline(ss, field, ','); v = atof(field.c_str());

            totalRows++;
            if (day < 1 || day > DAYS || hour < 0 || hour >= HOURS) continue;

            int d = day - 1;
            int h = hour;

            // Remove duplicate timestamps
            if (seen[d][h]) {
                duplicatesRemoved++;
                continue;
            }
            seen[d][h] = true;

            // Store in struct array
            records[recordCount].day = day;
            records[recordCount].hour = hour;
            records[recordCount].kWh = kwh;
            records[recordCount].voltage = v;
            recordCount++;

            if (kwh == -999.0 || v == 0.0) {
                outagesFixed++;
                usage[d][h] = -999.0;
                volt[d][h] = 0.0;
                valid[d][h] = false;
            } else if (kwh < 0.0) {
                negativesFixed++;
                usage[d][h] = kwh;
                volt[d][h] = v;
                valid[d][h] = false;
            } else {
                usage[d][h] = kwh;
                volt[d][h] = v;
                valid[d][h] = true;
            }
        }
        fin.close();

        // Replace negative and outage values with average of neighboring valid hours
        for (int d = 0; d < DAYS; d++) {
            for (int h = 0; h < HOURS; h++) {
                if (!valid[d][h]) {
                    usage[d][h] = neighborAverage(d, h, valid);
                    if (volt[d][h] == 0.0) {
                        volt[d][h] = 225.0;
                    }
                }
            }
        }

        // Write cleaned dataset to file
        ofstream fout("meter_readings_cleaned.csv");
        fout << "Day,Hour,kWh,Voltage\n";
        for (int d = 0; d < DAYS; d++) {
            for (int h = 0; h < HOURS; h++) {
                fout << (d + 1) << "," << h << ","
                     << fixed << setprecision(2) << usage[d][h] << ","
                     << setprecision(1) << volt[d][h] << "\n";
            }
        }
        fout.close();

        loadTariff("tariff.txt");
        loadAppliances("appliances.csv");
        dataLoaded = true;

        cout << "\n  ================ DATA CLEANING SUMMARY ================\n";
        cout << "  Total Raw Rows Read      : " << totalRows << endl;
        cout << "  Unique Clean Records     : " << (DAYS * HOURS) << endl;
        cout << "  Duplicates Removed       : " << duplicatesRemoved << endl;
        cout << "  Negative Readings Fixed  : " << negativesFixed << endl;
        cout << "  Outages (-999/0V) Fixed  : " << outagesFixed << endl;
        cout << "  Cleaned file saved       : meter_readings_cleaned.csv\n";
        cout << "  =======================================================\n";
    }

    // [2] Daily & Hourly Statistics + Top 3 Days
    void showUsageStatistics() {
        if (!dataLoaded) { cout << "\n  Please load meter data first (Option 1).\n"; return; }

        double dailyTotals[DAYS];
        computeDailyTotals(dailyTotals);

        double monthlyTotal = 0.0;
        for (int d = 0; d < DAYS; d++) monthlyTotal += dailyTotals[d];

        double dailyMean = calculateMean(dailyTotals, DAYS);
        double dailyMedian = calculateMedian(dailyTotals, DAYS);
        double dailyStd = calculateStdDev(dailyTotals, DAYS, dailyMean);

        // Hourly averages across 30 days
        double hourlyAvg[HOURS];
        int peakHour = 0, offPeakHour = 0;
        for (int h = 0; h < HOURS; h++) {
            double sum = 0.0;
            for (int d = 0; d < DAYS; d++) sum += usage[d][h];
            hourlyAvg[h] = sum / DAYS;
            if (hourlyAvg[h] > hourlyAvg[peakHour]) peakHour = h;
            if (hourlyAvg[h] < hourlyAvg[offPeakHour]) offPeakHour = h;
        }

        // Find Top 3 highest-usage days
        int topDay[3] = {0, 1, 2};
        double copyDaily[DAYS];
        int dayIndex[DAYS];
        for (int d = 0; d < DAYS; d++) {
            copyDaily[d] = dailyTotals[d];
            dayIndex[d] = d + 1;
        }
        for (int i = 0; i < DAYS - 1; i++) {
            for (int j = 0; j < DAYS - i - 1; j++) {
                if (copyDaily[j] < copyDaily[j + 1]) {
                    swapDouble(&copyDaily[j], &copyDaily[j + 1]);
                    int tempIdx = dayIndex[j];
                    dayIndex[j] = dayIndex[j + 1];
                    dayIndex[j + 1] = tempIdx;
                }
            }
        }

        cout << fixed << setprecision(2);
        cout << "\n  ================== USAGE STATISTICS ===================\n";
        cout << "  Monthly Total Usage      : " << monthlyTotal << " kWh\n";
        cout << "  Daily Mean               : " << dailyMean << " kWh/day\n";
        cout << "  Daily Median             : " << dailyMedian << " kWh/day\n";
        cout << "  Daily Std Deviation      : " << dailyStd << " kWh\n";
        cout << "  Peak Hour (Avg)          : Hour " << peakHour << ":00 (" << hourlyAvg[peakHour] << " kWh)\n";
        cout << "  Off-Peak Hour (Avg)      : Hour " << offPeakHour << ":00 (" << hourlyAvg[offPeakHour] << " kWh)\n";
        cout << "  -------------------------------------------------------\n";
        cout << "  Top 3 Highest-Usage Days:\n";
        for (int i = 0; i < 3; i++) {
            cout << "    " << (i + 1) << ". Day " << setw(2) << dayIndex[i]
                 << " -> " << copyDaily[i] << " kWh\n";
        }
        cout << "  =======================================================\n";
    }

    // [3] Min-Max & Z-Score Normalization + Abnormal Day Detection (|z| > 2)
    void showAbnormalDays() {
        if (!dataLoaded) { cout << "\n  Please load meter data first (Option 1).\n"; return; }

        double dailyTotals[DAYS];
        computeDailyTotals(dailyTotals);

        double mean = calculateMean(dailyTotals, DAYS);
        double stdDev = calculateStdDev(dailyTotals, DAYS, mean);

        double minVal = dailyTotals[0], maxVal = dailyTotals[0];
        for (int d = 1; d < DAYS; d++) {
            if (dailyTotals[d] < minVal) minVal = dailyTotals[d];
            if (dailyTotals[d] > maxVal) maxVal = dailyTotals[d];
        }

        cout << fixed << setprecision(2);
        cout << "\n  ======== NORMALIZATION & ABNORMAL DAYS (|z| > 2) ========\n";
        cout << "  Day  |  kWh   | Min-Max | Z-Score | Status\n";
        cout << "  ---------------------------------------------------------\n";
        int abnormalCount = 0;
        for (int d = 0; d < DAYS; d++) {
            double minMax = (maxVal > minVal) ? (dailyTotals[d] - minVal) / (maxVal - minVal) : 0.0;
            double z = (stdDev > 0) ? (dailyTotals[d] - mean) / stdDev : 0.0;

            if (fabs(z) > 2.0) {
                abnormalCount++;
                cout << "  " << setw(3) << (d + 1) << "  | "
                     << setw(6) << dailyTotals[d] << " |  "
                     << setw(5) << minMax << "  | "
                     << setw(7) << z << " | "
                     << (z > 0 ? "[ABNORMAL - HIGH USAGE]" : "[ABNORMAL - POSSIBLE OUTAGE]") << endl;
            }
        }
        if (abnormalCount == 0) {
            cout << "  No days exceeded |z| > 2.\n";
        }
        cout << "  =========================================================\n";
    }

    // [4] Generate Bill, Save bill.txt (overwrite), Append history.txt
    void generateBill() {
        if (!dataLoaded) { cout << "\n  Please load meter data first (Option 1).\n"; return; }

        double totalUnits = 0.0, peakUnits = 0.0, offPeakUnits = 0.0;
        for (int d = 0; d < DAYS; d++) {
            for (int h = 0; h < HOURS; h++) {
                totalUnits += usage[d][h];
                if (h >= peakStartHour && h <= peakEndHour) {
                    peakUnits += usage[d][h];
                } else {
                    offPeakUnits += usage[d][h];
                }
            }
        }

        double slabCharge = computeSlabCharge(totalUnits);
        double peakCharge = peakUnits * peakSurcharge;
        double energyCharges = slabCharge + peakCharge;
        double gst = energyCharges * (gstPercent / 100.0);
        double duty = energyCharges * (dutyPercent / 100.0);
        double totalBill = energyCharges + gst + duty + fixedCharge + tvFee;

        cout << fixed << setprecision(2);
        cout << "\n  ================= MONTHLY ELECTRICITY BILL =================\n";
        cout << "  Total Units Consumed     : " << totalUnits << " kWh\n";
        cout << "  Peak Units (" << peakStartHour << ":00-" << peakEndHour << ":59)  : " << peakUnits << " kWh\n";
        cout << "  Off-Peak Units           : " << offPeakUnits << " kWh\n";
        cout << "  ------------------------------------------------------------\n";
        cout << "  Slab Charges             : Rs. " << slabCharge << endl;
        cout << "  Peak Surcharge           : Rs. " << peakCharge << endl;
        cout << "  Energy Charges (Subtotal): Rs. " << energyCharges << endl;
        cout << "  GST (" << gstPercent << "%)              : Rs. " << gst << endl;
        cout << "  Electricity Duty (" << dutyPercent << "%)  : Rs. " << duty << endl;
        cout << "  Fixed Charge             : Rs. " << fixedCharge << endl;
        cout << "  TV Fee                   : Rs. " << tvFee << endl;
        cout << "  ------------------------------------------------------------\n";
        cout << "  TOTAL PAYABLE BILL       : Rs. " << totalBill << endl;
        cout << "  ============================================================\n";

        // Overwrite bill.txt
        ofstream bout("bill.txt");
        bout << fixed << setprecision(2);
        bout << "SMART ENERGY METER - ITEMIZED MONTHLY BILL\n";
        bout << "Total Units: " << totalUnits << " kWh\n";
        bout << "Peak Units: " << peakUnits << " kWh | Off-Peak Units: " << offPeakUnits << " kWh\n";
        bout << "Slab Charges: Rs. " << slabCharge << "\n";
        bout << "Peak Surcharge: Rs. " << peakCharge << "\n";
        bout << "Energy Charges: Rs. " << energyCharges << "\n";
        bout << "GST (" << gstPercent << "%): Rs. " << gst << "\n";
        bout << "Electricity Duty (" << dutyPercent << "%): Rs. " << duty << "\n";
        bout << "Fixed Charge: Rs. " << fixedCharge << "\n";
        bout << "TV Fee: Rs. " << tvFee << "\n";
        bout << "TOTAL BILL: Rs. " << totalBill << "\n";
        bout.close();

        // Append summary to history.txt
        ofstream hout("history.txt", ios::app);
        hout << fixed << setprecision(2);
        hout << "Units=" << totalUnits << " kWh | Peak=" << peakUnits
             << " | OffPeak=" << offPeakUnits << " | TotalBill=Rs." << totalBill << "\n";
        hout.close();

        cout << "  [SAVED] Itemized bill overwritten to bill.txt\n";
        cout << "  [SAVED] Summary appended to history.txt\n";
    }

    // [5] What-If Savings Calculation
    void whatIfSavings() {
        if (!dataLoaded) { cout << "\n  Please load meter data first (Option 1).\n"; return; }

        double percent;
        cout << "\n  Enter peak-hour reduction percentage (0-100): ";
        while (!(cin >> percent) || percent < 0 || percent > 100) {
            cin.clear();
            cin.ignore(1000, '\n');
            cout << "  Invalid input. Enter a number between 0 and 100: ";
        }

        double totalUnits = 0.0, peakUnits = 0.0;
        for (int d = 0; d < DAYS; d++) {
            for (int h = 0; h < HOURS; h++) {
                totalUnits += usage[d][h];
                if (h >= peakStartHour && h <= peakEndHour) peakUnits += usage[d][h];
            }
        }

        double oldEnergy = computeSlabCharge(totalUnits) + peakUnits * peakSurcharge;
        double oldBill = oldEnergy * (1.0 + (gstPercent + dutyPercent) / 100.0) + fixedCharge + tvFee;

        double savedPeakUnits = peakUnits * (percent / 100.0);
        double newPeak = peakUnits - savedPeakUnits;
        double newTotal = totalUnits - savedPeakUnits;
        double newEnergy = computeSlabCharge(newTotal) + newPeak * peakSurcharge;
        double newBill = newEnergy * (1.0 + (gstPercent + dutyPercent) / 100.0) + fixedCharge + tvFee;

        cout << fixed << setprecision(2);
        cout << "\n  ================== WHAT-IF SAVINGS REPORT ==================\n";
        cout << "  Current Total Bill       : Rs. " << oldBill << endl;
        cout << "  New Bill (" << percent << "% less peak): Rs. " << newBill << endl;
        cout << "  Units Saved              : " << savedPeakUnits << " kWh\n";
        cout << "  Estimated Savings        : Rs. " << (oldBill - newBill) << endl;
        cout << "  ============================================================\n";
    }

    // [6] Synthetic Month Probability Simulation
    void simulateSyntheticMonth() {
        if (!dataLoaded) { cout << "\n  Please load meter data first (Option 1).\n"; return; }

        double realTotal = 0.0;
        for (int d = 0; d < DAYS; d++) {
            for (int h = 0; h < HOURS; h++) realTotal += usage[d][h];
        }

        double simDaily[DAYS];
        double simTotal = 0.0;
        for (int d = 0; d < DAYS; d++) {
            double daySum = 0.0;
            for (int h = 0; h < HOURS; h++) {
                double hourSum = 0.0;
                for (int a = 0; a < applianceCount; a++) {
                    if (h >= appliances[a].startHour && h <= appliances[a].endHour) {
                        double r = (double)rand() / RAND_MAX;
                        if (r < appliances[a].probOn) {
                            hourSum += appliances[a].powerKW;
                        }
                    }
                }
                daySum += hourSum;
            }
            simDaily[d] = daySum;
            simTotal += daySum;
        }

        double simMean = calculateMean(simDaily, DAYS);
        cout << fixed << setprecision(2);
        cout << "\n  ============= SYNTHETIC MONTH SIMULATION ==============\n";
        cout << "  Appliances Loaded        : " << applianceCount << endl;
        cout << "  Real Monthly Total       : " << realTotal << " kWh (Mean: " << realTotal / DAYS << "/day)\n";
        cout << "  Simulated Monthly Total  : " << simTotal << " kWh (Mean: " << simMean << "/day)\n";
        cout << "  Difference               : " << (simTotal - realTotal) << " kWh\n";
        cout << "  =======================================================\n";
    }

    // [7] Overload Warning Logic Rule:
    // Overload = (kWh > limit) OR (Voltage < 200 AND kWh > limit / 2)
    void checkOverloadWarnings() {
        if (!dataLoaded) { cout << "\n  Please load meter data first (Option 1).\n"; return; }

        int warnings = 0;
        cout << fixed << setprecision(2);
        cout << "\n  ============== OVERLOAD WARNING CHECK =================\n";
        cout << "  Rule: (kWh > " << loadLimitKWh << ") OR (Voltage < 200 AND kWh > " << loadLimitKWh / 2.0 << ")\n";
        cout << "  -------------------------------------------------------\n";
        for (int d = 0; d < DAYS; d++) {
            for (int h = 0; h < HOURS; h++) {
                bool cond1 = (usage[d][h] > loadLimitKWh);
                bool cond2 = (volt[d][h] < 200.0 && usage[d][h] > loadLimitKWh / 2.0);
                if (cond1 || cond2) {
                    warnings++;
                    cout << "  Day " << setw(2) << (d + 1) << ", Hour " << setw(2) << h
                         << " | kWh=" << setw(5) << usage[d][h]
                         << " | Voltage=" << setw(5) << volt[d][h]
                         << "V  [OVERLOAD]\n";
                }
            }
        }
        if (warnings == 0) cout << "  No overload warnings detected.\n";
        else cout << "  Total Overload Hours: " << warnings << endl;
        cout << "  =======================================================\n";
    }
};

// -------------------- MAIN MENU --------------------
int main() {
    srand((unsigned int)time(0));
    EnergyAnalyzer analyzer;
    int choice;

    do {
        cout << "\n===========================================================\n";
        cout << "       SMART ENERGY METER & ELECTRICITY BILL ANALYZER      \n";
        cout << "===========================================================\n";
        cout << "  [1] Load Meter Data (Clean & Prepare)\n";
        cout << "  [2] Usage Statistics (Daily/Hourly/Top 3 Days)\n";
        cout << "  [3] Abnormal Days (Min-Max & Z-Score)\n";
        cout << "  [4] Generate Bill (Save bill.txt & history.txt)\n";
        cout << "  [5] What-If Savings Calculator\n";
        cout << "  [6] Simulate Synthetic Month (Probability Task)\n";
        cout << "  [7] Overload Warnings (Logic Rule Check)\n";
        cout << "  [0] Exit\n";
        cout << "-----------------------------------------------------------\n";
        cout << "  ENTER CHOICE: ";

        if (!(cin >> choice)) {
            cin.clear();
            cin.ignore(1000, '\n');
            choice = -1;
        }

        switch (choice) {
            case 1: analyzer.loadMeterData("meter_readings_raw.csv"); break;
            case 2: analyzer.showUsageStatistics(); break;
            case 3: analyzer.showAbnormalDays(); break;
            case 4: analyzer.generateBill(); break;
            case 5: analyzer.whatIfSavings(); break;
            case 6: analyzer.simulateSyntheticMonth(); break;
            case 7: analyzer.checkOverloadWarnings(); break;
            case 0: cout << "\n  Exiting program. Goodbye!\n"; break;
            default: cout << "\n  Invalid choice. Please enter 0 to 7.\n";
        }
    } while (choice != 0);

    return 0;
}
