#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h> // Needed for toupper() and isdigit()

// --- Constants ---
#define MAX_NAME_LEN 31
#define MAX_TITLE_LEN 32
#define MAX_Q_TEXT 256
#define MAX_OPT_TEXT 256
#define MAX_HINT_TEXT 128
#define MAX_MONSTER_NAME 32
#define MAX_DESC_LEN 128

// Game Balance Constants
#define TOTAL_MONSTER_CONFIGS 16 
#define FLEE_COST_MP 3

// Main Stage Composition
#define COUNT_EASY 5
#define COUNT_MED 4
#define COUNT_HARD 2
#define TOTAL_MAIN_STAGE_MONSTERS (COUNT_EASY + COUNT_MED + COUNT_HARD)

// Monster Type IDs in monsters.txt
#define ID_TYPE_EASY 4
#define ID_TYPE_MED 5
#define ID_TYPE_HARD 6

// --- Enums ---
typedef enum {
    DIFF_BASIC = 1, DIFF_EASY = 2, DIFF_MEDIUM = 3,
    DIFF_HARD = 4, DIFF_ADVANCED = 5, DIFF_BOSS = 6
} DifficultyLevel;

typedef enum {
    RESULT_WON,
    RESULT_LOST,
    RESULT_FLED
} CombatResult;

// --- Data Structures ---

// Immutable Data loaded from files
typedef struct {
    int id;
    DifficultyLevel difficulty;
    char questionText[MAX_Q_TEXT];
    char options[5][MAX_OPT_TEXT];
    int correctIndex; // 1-5
    char hintText[MAX_HINT_TEXT];
    int used; // 0=new, 1=asked
} Question;

typedef struct {
    int monsterId;
    char name[MAX_MONSTER_NAME];
    DifficultyLevel difficulty;
    int phasesToDefeat;
    int damageDealt;
    int pointsAwarded;
    int canFlee;
    char description[MAX_DESC_LEN];
} MonsterConfig;

// Mutable Player Data
typedef struct {
    int id;
    char name[MAX_NAME_LEN];
    char chosenTitle[MAX_TITLE_LEN];
    int currentHP;
    int maxHP;
    int mp;
    int score;
    int hasBossKey; // 0 = No, 1 = Yes (New Flag)
} Player;

// --- New Struct for Dialogue ---
typedef struct {
    int actorId;    // 0 = Narrator, 1-15 = Monsters, 16 = Boss
    int sequenceId; // For Narrator: Specific moment ID. For Monsters: Just an index.
    char text[MAX_Q_TEXT]; // Reusing existing constant for size
} DialogueLine;

// --- Scoreboard -- 

typedef struct {
    int id;
    char name[MAX_NAME_LEN];
    int score;
    char title[MAX_TITLE_LEN];
} ScoreEntry;

// --- Globals for Game Data ---
MonsterConfig monsterConfigs[TOTAL_MONSTER_CONFIGS];
Question *globalQuestionPool = NULL;
int totalQuestionCount = 0;

// --- Global for Dialogue ---
DialogueLine *globalDialogues = NULL;
int totalDialogueCount = 0;


// ==========================================
// Function Prototypes
// ==========================================

// Menu & Setup
void clearInputBuffer();
void readString(char *buffer, int maxLength);
int showMainMenu();
int handlePlaySetup(Player *p);
void startGame(Player *p);

// Data Loading
void loadGameData();
void loadMonsters(const char* filename);
void loadAllQuestions(const char* filename);
void cleanupMemory();

// Game Logic
void runBasicStage(Player *user);
void runMainStage(Player *user);
void runRestStop(Player *user);
CombatResult runCombatEncounter(Player *user, MonsterConfig monster);
Question* getRandomUnusedQuestion(DifficultyLevel neededDiff);
MonsterConfig* getMonsterConfigById(int id);
void shuffleArray(int *array, int n);
void runAdvancedStage(Player *user);
void runBossStage(Player *user);

// Scoreboard Functions
int getNextUniqueId();
int isNameTaken(const char* name);
void saveScoreToBoard(Player *p);
void displayScoreboard();
int compareScores(const void *a, const void *b); // Comparator for qsort

// Guidebook / Bestiary Functions
int getPlayerIdByName(const char *searchName); // Looks up ID in scoreboard
void displayGuidebook(int targetPlayerId);     // Updated to take an ID
void unlockMonsterEntry(int playerId, int monsterId); // Updated to take an ID

// Dialogue Functions
void loadDialogues(const char* filename);
void printNarratorDialogue(int sequenceId);
void printMonsterDialogue(int monsterId);
void printBossDialogue(int monsterId, const char* playerName);

// ==========================================
// Main Driver
// ==========================================
int main() {
    srand(time(NULL)); // Seed randomizer

    // 1. Initialize Player Struct Safely (Empty start)
    Player user;
    memset(&user, 0, sizeof(Player));

    // 2. Load Game Data BEFORE menu starts
    printf("Initializing game engine...\n");
    loadGameData();

    if (globalQuestionPool == NULL || totalQuestionCount == 0) {
        printf("\n*** FATAL ERROR: Could not load game data. Check *.txt files. ***\n");
        // Pause so user can see error if running from IDE
        printf("Press Enter to exit.");
        clearInputBuffer(); 
        return 1;
    } else {
         printf("Data loaded successfully.\n");
    }

    // 3. Main Menu Loop
    int running = 1;
    while (running) {
        int choice = showMainMenu();

        switch (choice) {
            case 1: // Play
                // If setup returns 1 (ready), break menu loop and start game
                if (handlePlaySetup(&user)) {
                     running = 0; // Exit main menu loop
                     startGame(&user); // Proceed to the actual game
                }
                // If returns 0 (chose "No" at confirmation), loop continues back to menu
                break;
            case 2: // Scoreboard
                displayScoreboard(); // <--- Call the new function
                // Wait for user before returning to menu
                printf("\nPress Enter to return to menu.");
                clearInputBuffer(); 
                break;
            case 3: // Search Guidebooks
            printf("\n--- Guidebook Search ---\n");
            printf("1. Search by Player ID\n");
            printf("2. Search by Player Name\n");
            printf("Enter choice: ");
            int searchChoice;
            if (scanf("%d", &searchChoice) != 1) { clearInputBuffer(); searchChoice = 0; }
            else clearInputBuffer();

            int targetId = -1;

            if (searchChoice == 1) {
                printf("Enter Player ID: ");
                scanf("%d", &targetId); clearInputBuffer();
            } 
            else if (searchChoice == 2) {
                char searchName[MAX_NAME_LEN];
                printf("Enter Player Name: ");
                readString(searchName, MAX_NAME_LEN);
                targetId = getPlayerIdByName(searchName);
                if (targetId == -1) {
                    printf(">> Player '%s' not found in scoreboard.\n", searchName);
                }
            }

            if (targetId != -1) {
                displayGuidebook(targetId);
            }
            break;
            case 4: // Quit
                printf("\nGoodbye, Eco-Warrior!\n");
                running = 0;
                break;
            default:
                printf("\nInvalid selection.\n");
                break;
        }
    }

    // 4. Cleanup before exiting program
    cleanupMemory();
    return 0;
}

// ==========================================
// Menu & Setup Implementations
// ==========================================

void clearInputBuffer() {
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

void readString(char *buffer, int maxLength) {
    if (fgets(buffer, maxLength, stdin) != NULL) {
        size_t len = strlen(buffer);
        if (len > 0 && buffer[len - 1] == '\n') {
            buffer[len - 1] = '\0';
        }
    }
}

int showMainMenu() {
    int choice = 0;
    do {
	    printf("       .\n");
    printf("      \":\"\n");
    printf("    ___:____     |\"\\/\"|\n");
    printf("  ,'        `.    \\  /\n");
    printf("  |  O        \\___/  |\n");
    printf("~^~^~^~^~^~^~^~^~^~^~^~^~\n");
        printf("\n=============================\n  ECO-QUEST: OCEAN DEFENDER\n=============================\n"); 
printf("Welcome to ECO-QUEST!.\nYou must fight various monsters threatening our\noceans. Find the answer to as many questions as you can,\nscore points, and defeat the final boss to win.\n"); 	
	printf("1. Play\n2. Scoreboard\n3. Search Guidebooks\n4. Quit\nEnter selection (1-4): ");
        if (scanf("%d", &choice) != 1) { clearInputBuffer(); choice = 0; } else { clearInputBuffer(); }
    } while (choice < 1 || choice > 4);
    return choice;
}

int handlePlaySetup(Player *p) {
    printf("\n--- New Game Setup ---\n");
    
   // --- UPDATED NAME INPUT LOOP ---
    int validName = 0;
    do {
        printf("Enter your player name (Max 30 chars): ");
        readString(p->name, MAX_NAME_LEN);
        
        if (strlen(p->name) == 0) {
            printf("Name cannot be empty.\n");
        } 
        else if (isNameTaken(p->name)) {
            printf(">> That name is already taken by another adventurer.\n");
            printf(">> Please choose a unique name.\n");
        } 
        else {
            validName = 1;
        }
    } while (!validName);
    
    // --- ASSIGN ID ---
    p->id = getNextUniqueId(); 
    // -----------------

    printf("\nWhich of these ocean topics interests you the most?\n");
    printf("1. How oceans make the oxygen we breathe\n");
    printf("2. The food the ocean provides for us\n");
    printf("3. Plants and animals in the ocean\n");
    printf("4. The influence ocean has on the weather and climate\n");
    printf("5. Projects to protect the ocean\n");
    
    int interestChoice = 0;
    do {
        printf("Enter your choice (1-5): ");
        if (scanf("%d", &interestChoice) != 1) {
            clearInputBuffer(); interestChoice = 0;
        } else {
            clearInputBuffer();
        }
        if (interestChoice < 1 || interestChoice > 5) printf("Please choose 1-5.\n");
    } while (interestChoice < 1 || interestChoice > 5);

    switch (interestChoice) {
        case 1: strcpy(p->chosenTitle, "Marine Purifier"); break;
        case 2: strcpy(p->chosenTitle, "Ocean Chef"); break;
        case 3: strcpy(p->chosenTitle, "Marine Biologist"); break;
        case 4: strcpy(p->chosenTitle, "Climate Preserver"); break;
        case 5: strcpy(p->chosenTitle, "Ocean Guardian"); break;
    }

    printf("\n========================================\n");
    printf("Welcome, %s (ID: %d).\n", p->name, p->id); // Show ID
    printf("We are on a quest to defeat environmental monsters to find the %s.\n", p->chosenTitle);
    printf("You must defeat as many monsters as you can to gain a \nhigher score, and become a better warrior."); 
    printf("\nAre you ready?\n1. Yes\n2. No\n");
    
    int readyChoice = 0;
    do {
        printf("Enter selection (1-2): ");
         if (scanf("%d", &readyChoice) != 1) {
            clearInputBuffer(); readyChoice = 0;
        } else {
            clearInputBuffer();
        }
    } while (readyChoice < 1 || readyChoice > 2);

    if (readyChoice == 2) {
        printf("\nReturn when you are ready.\n");
        return 0;
    }
    return 1; 
}

// ==========================================
// Game Flow & Logic Implementations
// ==========================================

// The bridge between setup and gameplay
void startGame(Player *user) {
    // 1. Set Initial Game Stats
    user->maxHP = 50;
    user->currentHP = 50;
    user->mp = 20;
    user->score = 0;
    user->hasBossKey = 0;
    
    // ============================================================
    // DEBUG / TESTING SECTION
    // Uncomment the lines below to skip directly to Advanced Stage
    // ============================================================
    
    // comment code: test16 
    
    // user->currentHP = 9999; // Testing 
    // user->mp = 9999; // Testing 
    
    /*
    
    printf("\n[DEBUG MODE ACTIVE]\n");
    printf("Skipping Basic and Main stages...\n");
    
    // Give "Cheat" stats so we can test the Rest Stop shop
    user->score = 500; 
    user->mp = 50; 
    user->currentHP = 60; // Set to 60 to test healing
    user->hasBossKey = 1;
    
    // COMMENT THESE OUT TO SKIP THEM:
    // runBasicStage(user);
    // if (user->currentHP > 0) runMainStage(user); 
    // if (user->currentHP > 0) runAdvancedStage(user);
    
    */


    // ============================================================
    // END DEBUG SECTION
    // ============================================================

    printf("\nStarting game for %s...\n", user->name);
    printf("Stats initialized: HP %d/%d | MP %d | Score %d\n", 
           user->currentHP, user->maxHP, user->mp, user->score);
    printf("Goal: Defeat Alpha, Beta, and Gamma basic threats.\n");

    // 2. Run Phase 1
    runBasicStage(user);

    // 3. Post-Stage Check
    if (user->currentHP > 0) {
        printf("\n*** BASIC STAGE COMPLETE! ***\n");
        printf("You are ready for deeper challenges.\n");
        // Future: Transition to Easy/Med/Hard stage here (done now)
        runMainStage(user); 
    } else {
        printf("\n*** GAME OVER ***\n");
        printf("The environmental threats were too overwhelming.\n");
    }
    
    if (user->currentHP > 0) {
       runRestStop(user);
    }
    
    if (user->currentHP > 0) {
       runAdvancedStage(user);
    }
    
    // Phase 4: Boss Check
    if (user->currentHP > 0) {
        if (user->hasBossKey) {
            printf("\nYou insert the Key into the final gate...\n");
            printf("The path to the Final Boss is open!\n");
            
            // --- CALL THE BOSS ---
            runBossStage(user); 
            
            if (user->currentHP > 0) {
                printf("\n******************************************\n");
                printf("             MISSION ACCOMPLISHED         \n");
                printf("******************************************\n");
                printf("You have defeated the Climate Colossus and saved the ocean!\n");
                printf("The %s is now safe.\n", user->chosenTitle);
                // Save Score Logic would go here
            }

        } else {
            printf("\n--- MISSION FAILED ---\n");
            printf("You reached the end, but without the Key, you cannot enter the final chamber.\n");
            printf("Next time, you must stand your ground and defeat the Omega.\n");
            // Do NOT return here, let it fall through to show final stats
        }
    }

     // Game Over / Victory Display
    if (user->currentHP <= 0) {
        printf("\n*** GAME OVER ***\nThe environmental threats overwhelmed you.\n");
    } 
    // Note: True Victory message moves to inside runBossStage later
    
    printf("Final HP: %d | Final Score: %d\n", user->currentHP, user->score);
    
    printf("\nSaving your progress to history...\n");
    saveScoreToBoard(user);
}

// --- Basic Stage (Phase 1) ---
void runBasicStage(Player *user) {
    printf("\n=== PHASE 1: BASIC TRAINING ===\n");
    // IDs 1, 2, 3 in monsters.txt correspond to array indices 0, 1, 2
    for (int i = 0; i < 3; i++) {
        if (user->currentHP <= 0) break; 
        printf("\n--- Basic Encounter %d/3 ---\n", i + 1);
        // Basic monsters cannot be fled, result is either WON or LOST
        runCombatEncounter(user, monsterConfigs[i]);
    }
    if (user->currentHP > 0) printf("\n>>> Basic Training Complete! You are ready for the wild. <<<\n");
}

// --- Main Stage (Phase 2) ---
void runMainStage(Player *user) {
    printf("\n=== PHASE 2: INTO THE WILD (Random Encounters) ===\n");
    printf("Info: You can now Flee from monsters (Cost: %d MP).\n", FLEE_COST_MP);

    // 1. Create the pool of unique monster IDs.
    // IDs 1-3 are Basic. IDs 4 through 14 are the unique Main Stage monsters.
    int monsterPool[TOTAL_MAIN_STAGE_MONSTERS];
    int currentUniqueId = 4; // Start right after Gamma (Basic)
    
    for(int i=0; i < TOTAL_MAIN_STAGE_MONSTERS; i++) {
        monsterPool[i] = currentUniqueId++;
    }
    // The pool now contains {4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14}

    // 2. Shuffle the pool of unique IDs
    shuffleArray(monsterPool, TOTAL_MAIN_STAGE_MONSTERS);

    // 3. Iterate through the shuffled encounters
    for (int i = 0; i < TOTAL_MAIN_STAGE_MONSTERS; i++) {
        if (user->currentHP <= 0) break;

        int uniqueId = monsterPool[i];
        MonsterConfig *config = getMonsterConfigById(uniqueId);
        
        if (config == NULL) {
            printf("Error: Could not find config for monster ID %d\n", uniqueId); continue;
        }

        printf("\n--- Wild Encounter %d/%d ---\n", i + 1, TOTAL_MAIN_STAGE_MONSTERS);
        CombatResult result = runCombatEncounter(user, *config);

        if (result == RESULT_FLED) {
            printf("You escaped, but the threat remains unaddressed (No points gained).\n");
        }
        // If WON, points were added in combat function. If LOST, loop breaks next iteration.
    }
}

// --- The Core Combat Engine (With Option Shuffling) ---
CombatResult runCombatEncounter(Player *user, MonsterConfig monster) {
    printf("A wild %s appears! (Difficulty: %d)\n", monster.name, monster.difficulty);
    printf("(Damage: %d | Total Points: %d", monster.damageDealt, monster.pointsAwarded);
    
    if (monster.canFlee) printf(" | Can Flee: Yes)\n"); else printf(" | Can Flee: No)\n");
    
    // --- NEW: MONSTER DIALOGUE ---
    if (monster.monsterId != 16) { // Don't print random lines for Boss here, Boss has special logic
        printMonsterDialogue(monster.monsterId);
    }
    // -----------------------------

    int currentPhase = 1;
    int pointsGainedSoFar = 0;

    // Loop through required phases
    while (currentPhase <= monster.phasesToDefeat && user->currentHP > 0) {
        if (monster.phasesToDefeat > 1) {
             printf("\n[Battle Phase %d of %d]\n", currentPhase, monster.phasesToDefeat);
        }

        Question *q = getRandomUnusedQuestion(monster.difficulty);
        if (q == NULL) { printf("Error: Out of questions for this difficulty!\n"); return RESULT_WON; }
        q->used = 1;

        // ============================================================
        // START SHUFFLE LOGIC
        // ============================================================
        
        // 1. Create an array of indices representing the 5 options
        int optIndices[5] = {0, 1, 2, 3, 4};

        // 2. Shuffle them (Fisher-Yates Algorithm)
        for (int i = 4; i > 0; i--) {
            int j = rand() % (i + 1);
            int temp = optIndices[i];
            optIndices[i] = optIndices[j];
            optIndices[j] = temp;
        }

        // 3. Determine the NEW correct number (1-5)
        // We look for which position holds the original correct index.
        // Note: q->correctIndex is 1-based, so we subtract 1 to match 0-based array.
        int currentCorrectChoice = -1;
        for (int i = 0; i < 5; i++) {
            if (optIndices[i] == (q->correctIndex - 1)) {
                currentCorrectChoice = i + 1; // The user sees this line number
                break;
            }
        }
        // ============================================================
        // END SHUFFLE LOGIC
        // ============================================================

        int phaseComplete = 0;
        
        // Retry loop (for Hints/Guidebook/Invalid Input)
        do {
            printf("\n[HP: %d | MP: %d]\nQ: %s\n", user->currentHP, user->mp, q->questionText);
            
            // Print Options using the SHUFFLED indices
            for(int i=0; i<5; i++) {
                // We print index i+1 (1, 2, 3...)
                // But we fetch the text from options[optIndices[i]]
                printf("  %d. %s\n", i+1, q->options[optIndices[i]]);
            }
            
            printf("Enter (1-5), 'H' for Hint (1 MP), 'G' for Guidebook");
            if (monster.canFlee) printf(", 'F' to Flee (%d MP)", FLEE_COST_MP);
            printf(": ");

            char inputChar;
            scanf(" %c", &inputChar); clearInputBuffer();
            inputChar = toupper(inputChar);
            
            if (inputChar == 'G') {
                displayGuidebook(user->id); 
                continue; 
            } else if (inputChar == 'H') {
                if (user->mp >= 1) {
                    user->mp--; printf("\n>>> HINT: %s <<<\n", q->hintText);
                } else { printf("\n>>> Not enough MP! <<<\n"); }
            } else if (monster.canFlee && inputChar == 'F') {
                if (user->mp >= FLEE_COST_MP) {
                    user->mp -= FLEE_COST_MP;
                    printf("\n>>> You fled the encounter! <<<\n");
                    return RESULT_FLED;
                } else { printf("\n>>> Not enough MP to flee! Need %d. <<<\n", FLEE_COST_MP); }
            } else if (isdigit(inputChar)) {
                int choice = inputChar - '0';
                if (choice >= 1 && choice <= 5) {
                    
                    // CHECK ANSWER AGAINST SHUFFLED TARGET
                    if (choice == currentCorrectChoice) {
                        printf("\n>> Correct! <<\n");
                        phaseComplete = 1;
                    } else {
                        printf("\n>> Wrong! took %d damage. <<\n", monster.damageDealt);
                        user->currentHP -= monster.damageDealt;
                    }

                } else { printf("Invalid option (1-5).\n"); }
            } else { printf("Invalid input.\n"); }

        } while (!phaseComplete && user->currentHP > 0);

        if (user->currentHP <= 0) return RESULT_LOST;

       // (Phase Points Logic - Unchanged)
       if (monster.phasesToDefeat == 1) {
            pointsGainedSoFar = monster.pointsAwarded;
        } 
        else if (monster.phasesToDefeat == 2) {
            if (currentPhase == 1) {
                int p1Points = monster.pointsAwarded * 0.25;
                pointsGainedSoFar += p1Points;
                printf("The monster is weakened! (+%d points)\n", p1Points);
            } else {
                pointsGainedSoFar = monster.pointsAwarded;
            }
        }
        else if (monster.phasesToDefeat == 3) {
            if (currentPhase == 1) {
                int p1Points = monster.pointsAwarded * 0.20;
                pointsGainedSoFar += p1Points;
                printf("The monster is weakened! (+%d points)\n", p1Points);
            } else if (currentPhase == 2) {
                int p2Points = monster.pointsAwarded * 0.30;
                pointsGainedSoFar += p2Points;
                printf("The monster is severely damaged! (+%d points)\n", p2Points);
            } else {
                pointsGainedSoFar = monster.pointsAwarded;
            }
        }
        currentPhase++;
    }

    printf("Monster defeated! Total gained: %d points.\n", pointsGainedSoFar);
    user->score += pointsGainedSoFar;
    
    unlockMonsterEntry(user->id, monster.monsterId);
    
    return RESULT_WON;
}

// --- Rest Stop (Between Main and Advanced) ---
void runRestStop(Player *user) {
    if (user->currentHP <= 0) return; // Dead players don't shop

    printf("\n==========================================\n");
    printf("           THE SAFE HAVEN\n");
    printf("==========================================\n");
    printf("You have discovered a safe zone before the final challenges.\n");
    printf("You can convert your resources into Health to recover.\n");

    int shopping = 1;
    while (shopping) {
        printf("\n[Current Stats] HP: %d/%d | MP: %d | Score: %d\n", 
               user->currentHP, user->maxHP, user->mp, user->score);
        
        printf("1. Convert 200 Score -> +20 HP\n");
        printf("2. Convert 5 MP      -> +15 HP\n");
        printf("3. Continue to Advanced Stage\n");
        printf("Enter choice (1-3): ");

        int choice;
        if (scanf("%d", &choice) != 1) {
            clearInputBuffer();
            choice = 0;
        }

        if (choice == 1) {
            // SCORE TO HP
            if (user->score >= 200) {
                if (user->currentHP >= user->maxHP) {
                    printf(">> You are already at full health!\n");
                } else {
                    user->score -= 200;
                    user->currentHP += 20;
                    if (user->currentHP > user->maxHP) user->currentHP = user->maxHP; // Cap at Max
                    printf(">> Vitality restored! Score decreased.\n");
                }
            } else {
                printf(">> Not enough Score points!\n");
            }
        } 
        else if (choice == 2) {
            // MP TO HP
            if (user->mp >= 5) {
                if (user->currentHP >= user->maxHP) {
                    printf(">> You are already at full health!\n");
                } else {
                    user->mp -= 5;
                    user->currentHP += 15;
                    if (user->currentHP > user->maxHP) user->currentHP = user->maxHP; // Cap at Max
                    printf(">> Vitality restored! MP decreased.\n");
                }
            } else {
                printf(">> Not enough MP!\n");
            }
        } 
        else if (choice == 3) {
            printf("You gather your gear and head toward the Advanced threats...\n");
            shopping = 0;
        } 
        else {
            printf("Invalid choice.\n");
        }
    }
}

// --- Advanced Stage (Phase 3) ---
void runAdvancedStage(Player *user) {
    printf("\n=== PHASE 3: THE GATEKEEPER ===\n");
    printf("A massive shadow blocks the path to the final challenge.\n");
    printf("You must DEFEAT this monster to obtain the Key to the Boss.\n");
    printf("Warning: Fleeing will save your life, but you will fail the mission.\n");
    
    printNarratorDialogue(1);

    // ID 15 is Omega (Advanced)
    int advancedId = 15;
    MonsterConfig *omega = getMonsterConfigById(advancedId);

    if (omega == NULL) {
        printf("Error: Could not find Advanced Monster config.\n");
        return;
    }

    CombatResult result = runCombatEncounter(user, *omega);

    if (result == RESULT_WON) {
        printf("\n>>> VICTORY! <<<\n");
        printf("The Omega dissolves, leaving behind a shimmering object.\n");
        printf("*** YOU OBTAINED THE BOSS KEY! ***\n");
        unlockMonsterEntry(user->id, omega->monsterId);
        user->hasBossKey = 1;
    } 
    else if (result == RESULT_FLED) {
        printf("\n>>> ESCAPED! <<<\n");
        printf("You ran away from the Omega.\n");
        printf("You survived, but the Key remains with the monster.\n");
        user->hasBossKey = 0;
    }
    // If RESULT_LOST, user->currentHP is <= 0, handled in startGame
}

// --- Final Boss Stage (Phase 4) ---
void runBossStage(Player *user) {
    printf("\n==========================================\n");
    printf("         FINAL BOSS: THE CLIMATE COLOSSUS\n");
    printf("==========================================\n");
    
    printNarratorDialogue(2);
    
    // 1. Get Boss Config (ID 16)
    int bossId = 16;
    MonsterConfig *boss = getMonsterConfigById(bossId);
    
    if (boss == NULL) {
        printf("Error: Boss config not found.\n"); return;
    }

    printf("The Colossus rises from the polluted depths!\n");
    printf("It creates a storm of carbon emissions.\n");
    printf("To defeat it, you must calculate the exact power of our Mangrove Defenses.\n");
    
    int bossAlive = 1;
    
    while (bossAlive && user->currentHP > 0) {
        // 2. Generate Randomized Numbers (Elementary Math)
        // Rate: 5 to 15 kg per tree
        int rate = (rand() % 11) + 5; 
        // Trees: 10 to 50 trees
        int trees = (rand() % 41) + 10;
        
        long correctAnswer = (long)rate * trees;

        printf("\n[HP: %d/%d] The Colossus attacks!\n", user->currentHP, user->maxHP);
        printf("CALCULATION NEEDED:\n");
        printf("\"A Mangrove tree absorbs %d kg of CO2 per year.\"\n", rate);
        printf("\"We have planted %d trees in this sector.\"\n", trees);
        printf(">> How much total CO2 (in kg) will be absorbed? ");

        long playerAnswer;
        if (scanf("%ld", &playerAnswer) != 1) {
            clearInputBuffer();
            playerAnswer = -1; // Force wrong answer on bad input
        }

        // 3. Check Answer & Distribute Points
        long difference = labs(playerAnswer -correctAnswer);
        
        // Calculate 10% margin of error
	// In our case, we are rounding UP 
// Adding 9 before dividing ensures we round up (e.g., 75 -> 7.5 -> becomes 8)
        long margin = (correctAnswer + 9) / 10;
        if (margin < 1) margin = 1; // Minimum margin of 1

        if (difference == 0) {
            // --- EXACT HIT ---
            printf("\n>>> CRITICAL HIT! EXACT CALCULATION! <<<\n");
            printf("The Mangrove shield perfectly neutralizes the carbon storm!\n");
            printf("The Climate Colossus crumbles into dust.\n");
            
            user->score += boss->pointsAwarded;
            printf("Points Gained: %d\n", boss->pointsAwarded);
            unlockMonsterEntry(user->id, boss->monsterId);
            bossAlive = 0;
        } 
        else if (difference <= margin) {
            // --- CLOSE HIT (Within 10%) ---
            printf("\n>>> CLOSE ENOUGH! <<<\n");
            printf("Your calculation was slightly off (Correct: %ld), but the defenses hold!\n", correctAnswer);
            printf("The Colossus falls, but the backlash hurts you.\n");
            
            // Penalty: Half points, small damage
            int points = boss->pointsAwarded / 2;
            int recoil = 10; 
            
            user->score += points;
            user->currentHP -= recoil;
            printf("Points Gained: %d | Damage Taken: %d\n", points, recoil);
            unlockMonsterEntry(user->id, boss->monsterId);
            bossAlive = 0;
        } 
        else {
            // --- MISS ---
            printf("\n>>> CALCULATION ERROR! (Correct: %ld) <<<\n", correctAnswer);
            printf("The defenses fail! The Colossus strikes you directly!\n");
            
            user->currentHP -= boss->damageDealt;
            printf("You take %d damage!\n", boss->damageDealt);
            
            if (user->currentHP > 0) {
                printf("The numbers swirl and change... Get ready for the next attempt!\n");
            }
        }
    }
}

// ==========================================
// Scoreboard Implementation
// ==========================================

// 1. Check if name exists in file (Linear Search)
int isNameTaken(const char* name) {
    FILE *file = fopen("scoreboard.txt", "r");
    if (!file) return 0; // File doesn't exist yet, so name is free

    char line[256];
    char tempName[MAX_NAME_LEN];
    int tempId, tempScore;
    char tempTitle[MAX_TITLE_LEN];

    int taken = 0;
    while (fgets(line, sizeof(line), file)) {
        // Parse Format: ID,Name,Score,Title
        sscanf(line, "%d,%[^,],%d,%[^\n]", &tempId, tempName, &tempScore, tempTitle);
        if (strcasecmp(tempName, name) == 0) { // Case-insensitive check
            taken = 1;
            break;
        }
    }
    fclose(file);
    return taken;
}

// 2. Get next ID (Max ID in file + 1)
int getNextUniqueId() {
    FILE *file = fopen("scoreboard.txt", "r");
    if (!file) return 1; // Start at 1 if file doesn't exist

    char line[256];
    int maxId = 0;
    int tempId, tempScore;
    char tempName[MAX_NAME_LEN], tempTitle[MAX_TITLE_LEN];

    while (fgets(line, sizeof(line), file)) {
        sscanf(line, "%d,%[^,],%d,%[^\n]", &tempId, tempName, &tempScore, tempTitle);
        if (tempId > maxId) maxId = tempId;
    }
    fclose(file);
    return maxId + 1;
}

// 3. Append current player to file
void saveScoreToBoard(Player *p) {
    FILE *file = fopen("scoreboard.txt", "a"); // 'a' for append
    if (!file) {
        printf("Error: Could not save score.\n");
        return;
    }
    // Format: ID,Name,Score,Title
    fprintf(file, "%d,%s,%d,%s\n", p->id, p->name, p->score, p->chosenTitle);
    fclose(file);
    printf(">> Score saved to scoreboard.\n");
}

// 4. Comparator for qsort
// Rules: Higher Score first. If Score equal, Lower ID (Earlier player) first.
int compareScores(const void *a, const void *b) {
    ScoreEntry *entryA = (ScoreEntry *)a;
    ScoreEntry *entryB = (ScoreEntry *)b;

    // Sort by Score Descending
    if (entryB->score != entryA->score) {
        return entryB->score - entryA->score;
    }
    // Sort by ID Ascending (Tie-breaker)
    return entryA->id - entryB->id;
}

// 5. Load, Sort, and Display (Dynamic Memory)
void displayScoreboard() {
    FILE *file = fopen("scoreboard.txt", "r");
    if (!file) {
        printf("\n*** No scores recorded yet. Be the first! ***\n");
        return;
    }

    // Step A: Count lines to determine memory size
    int count = 0;
    char line[256];
    while (fgets(line, sizeof(line), file)) count++;
    rewind(file); // Go back to start of file

    if (count == 0) {
        fclose(file);
        printf("\n*** Scoreboard is empty. ***\n");
        return;
    }

    // Step B: Dynamically Allocate Memory
    ScoreEntry *board = (ScoreEntry*)malloc(sizeof(ScoreEntry) * count);
    if (!board) {
        printf("Memory allocation failed for scoreboard.\n");
        fclose(file);
        return;
    }

    // Step C: Load Data
    int i = 0;
    while (fgets(line, sizeof(line), file) && i < count) {
        // Note: sscanf format must match save format exactly
        sscanf(line, "%d,%[^,],%d,%[^\n]", 
               &board[i].id, board[i].name, &board[i].score, board[i].title);
        i++;
    }
    fclose(file);

    // Step D: Sort
    qsort(board, count, sizeof(ScoreEntry), compareScores);

    // Step E: Display
    printf("\n=================================================================\n");
    printf("                       HALL OF FAME                              \n");
    printf("=================================================================\n");
    // Updated header to include ID column
    printf("%-5s | %-5s | %-20s | %-10s | %-20s\n", "Rank", "ID", "Name", "Score", "Title");
    printf("-----------------------------------------------------------------\n");

    for (int k = 0; k < count; k++) {
        // Updated row print to include ID
        printf("#%-4d | %-5d | %-20s | %-10d | %-20s\n", 
               k + 1, 
               board[k].id, 
               board[k].name, 
               board[k].score, 
               board[k].title);
    }
    printf("=================================================================\n");

    // Step F: Free Memory
    free(board);
}

// ==========================================
// Guidebook / Bestiary Functions
// ==========================================

// Helper: Find a Player's ID using their Name from scoreboard.txt
int getPlayerIdByName(const char *searchName) {
    FILE *file = fopen("scoreboard.txt", "r");
    if (!file) return -1;

    char line[256];
    int id, score;
    char name[MAX_NAME_LEN], title[MAX_TITLE_LEN];

    int foundId = -1;
    while (fgets(line, sizeof(line), file)) {
        // Parse: ID,Name,Score,Title
        sscanf(line, "%d,%[^,],%d,%[^\n]", &id, name, &score, title);
        if (strcasecmp(name, searchName) == 0) {
            foundId = id;
            break;
        }
    }
    fclose(file);
    return foundId;
}

// Updated: Unlock for a SPECIFIC player
void unlockMonsterEntry(int playerId, int monsterId) {
    // 1. Check if this specific pair already exists
    FILE *read = fopen("unlocked_monsters.txt", "r");
    if (read) {
        int pId, mId;
        while (fscanf(read, "%d,%d", &pId, &mId) == 2) {
            if (pId == playerId && mId == monsterId) {
                fclose(read);
                return; // Already unlocked for this user
            }
        }
        fclose(read);
    }

    // 2. Append new pair
    FILE *append = fopen("unlocked_monsters.txt", "a");
    if (append) {
        fprintf(append, "%d,%d\n", playerId, monsterId);
        fclose(append);
        printf("\n>>> Guidebook updated! New entry added to your collection. <<<\n");
    }
}

// Updated: Display with Dynamic Memory and ID Filtering
void displayGuidebook(int targetPlayerId) {
    printf("\n======================================================\n");
    printf("               GUIDEBOOK (PLAYER ID: %d)              \n", targetPlayerId);
    printf("======================================================\n");

    FILE *file = fopen("unlocked_monsters.txt", "r");
    if (!file) {
        printf("No guidebook data found.\n");
        printf("Press Enter to return.");
        clearInputBuffer();
        return;
    }

    // --- Step 1: Count how many monsters this player has unlocked ---
    int count = 0;
    int pId, mId;
    while (fscanf(file, "%d,%d", &pId, &mId) == 2) {
        if (pId == targetPlayerId) count++;
    }
    rewind(file); // Reset file pointer to top

    if (count == 0) {
        printf("This player has not recorded any monsters yet.\n");
        fclose(file);
        printf("Press Enter to return.");
        clearInputBuffer();
        return;
    }

    // --- Step 2: Dynamically Allocate memory for their collection ---
    int *unlockedIds = (int*)malloc(sizeof(int) * count);
    if (!unlockedIds) {
        printf("Memory Error.\n");
        fclose(file);
        return;
    }

    // --- Step 3: Load the IDs into the array ---
    int index = 0;
    while (fscanf(file, "%d,%d", &pId, &mId) == 2) {
        if (pId == targetPlayerId) {
            unlockedIds[index++] = mId;
        }
    }
    fclose(file);

    // --- Step 4: Display Matching Monsters ---
    // Iterate through the game's full config list and check against player's list
    for (int i = 0; i < TOTAL_MONSTER_CONFIGS; i++) {
        int currentMonsterId = monsterConfigs[i].monsterId;
        
        // Linear search in the player's unlocked array
        int isUnlocked = 0;
        for(int j=0; j < count; j++) {
            if (unlockedIds[j] == currentMonsterId) {
                isUnlocked = 1;
                break;
            }
        }

        if (isUnlocked) {
            MonsterConfig m = monsterConfigs[i];
            printf("\n--- Entry #%d: %s ---\n", m.monsterId, m.name);
            
             // Print Difficulty
            char diffName[16];
            switch(m.difficulty) {
                case DIFF_BASIC: strcpy(diffName, "Basic"); break;
                case DIFF_EASY: strcpy(diffName, "Easy"); break;
                case DIFF_MEDIUM: strcpy(diffName, "Medium"); break;
                case DIFF_HARD: strcpy(diffName, "Hard"); break;
                case DIFF_ADVANCED: strcpy(diffName, "Advanced"); break;
                case DIFF_BOSS: strcpy(diffName, "BOSS"); break;
                default: strcpy(diffName, "Unknown"); break;
            }
            printf("Type: %s | Description: %s\n", diffName, m.description);
        }
    }

    // --- Step 5: Clean up ---
    free(unlockedIds);
    
    printf("\n======================================================\n");
    printf("Press Enter to return.");
    clearInputBuffer();
}

// ==========================================
// Dialogue Implementation
// ==========================================

void loadDialogues(const char* filename) {
    FILE *file = fopen(filename, "r");
    if (!file) { perror("Error opening dialogue.txt"); return; } // Soft fail, game can continue without text
    
    // 1. Count lines
    int count = 0;
    char buffer[512];
    while (fgets(buffer, sizeof(buffer), file)) count++;
    rewind(file);

    totalDialogueCount = count;
    globalDialogues = (DialogueLine*)malloc(sizeof(DialogueLine) * count);

    // 2. Load Data
    int i = 0;
    while (fgets(buffer, sizeof(buffer), file) && i < count) {
        DialogueLine *d = &globalDialogues[i];
        // Format: ActorID,SequenceID,Text
        sscanf(buffer, "%d,%d,%[^\n]", &d->actorId, &d->sequenceId, d->text);
        i++;
    }
    fclose(file);
    printf("Loaded %d dialogue lines.\n", count);
}

// Print specific Narrator line based on Sequence ID
void printNarratorDialogue(int sequenceId) {
    for (int i = 0; i < totalDialogueCount; i++) {
        if (globalDialogues[i].actorId == 0 && globalDialogues[i].sequenceId == sequenceId) {
            printf("%s\n", globalDialogues[i].text);
            return; // Found it, print and exit
        }
    }
}

// Print a RANDOM line belonging to a specific monster ID
void printMonsterDialogue(int monsterId) {
    // 1. Find indices of all lines belonging to this monster
    int matchingIndices[10]; // Assuming max 10 lines per monster
    int matchCount = 0;

    for (int i = 0; i < totalDialogueCount; i++) {
        if (globalDialogues[i].actorId == monsterId) {
            if (matchCount < 10) {
                matchingIndices[matchCount++] = i;
            }
        }
    }

    if (matchCount > 0) {
        // 2. Pick random index
        int r = rand() % matchCount;
        int trueIndex = matchingIndices[r];
        printf("\n>> \"%s\" <<\n", globalDialogues[trueIndex].text);
    }
}

// Special Boss Print
void printBossDialogue(int monsterId, const char* playerName) {
    for (int i = 0; i < totalDialogueCount; i++) {
        if (globalDialogues[i].actorId == monsterId) {
            printf("\nTHE CLIMATE COLOSSUS: %s ... %s\n", playerName, globalDialogues[i].text);
            return;
        }
    }
}

// --- Helpers ---

MonsterConfig* getMonsterConfigById(int id) {
    for(int i=0; i<TOTAL_MONSTER_CONFIGS; i++) {
        if (monsterConfigs[i].monsterId == id) return &monsterConfigs[i];
    }
    return NULL;
}

Question* getRandomUnusedQuestion(DifficultyLevel neededDiff) {
    int found = 0;
    for(int i=0; i < totalQuestionCount; i++) if(globalQuestionPool[i].difficulty == neededDiff && !globalQuestionPool[i].used) found = 1;
    if(!found) return NULL;
    while(1) {
        int r = rand() % totalQuestionCount;
        if (globalQuestionPool[r].difficulty == neededDiff && !globalQuestionPool[r].used) return &globalQuestionPool[r];
    }
}

// Standard Fisher-Yates shuffle algorithm
void shuffleArray(int *array, int n) {
    for (int i = n - 1; i > 0; i--) {
        int j = rand() % (i + 1);
        int temp = array[i];
        array[i] = array[j];
        array[j] = temp;
    }
}

// ==========================================
// Data Loading & Cleanup Implementations
// ==========================================

void loadGameData() {
    loadMonsters("monsters.txt");
    loadAllQuestions("questions.txt");
    loadDialogues("dialogue.txt"); //
}
void loadMonsters(const char* filename) {
    FILE *file = fopen(filename, "r");
    if (!file) { perror("Error opening monsters.txt"); exit(1); }
    char line[512]; int count = 0;
    // Load up to the total config limit
    while (fgets(line, sizeof(line), file) && count < TOTAL_MONSTER_CONFIGS) {
        MonsterConfig *m = &monsterConfigs[count];
        sscanf(line, "%d,%[^,],%d,%d,%d,%d,%d,%[^\n]", 
               &m->monsterId, 
               m->name, 
               (int*)&m->difficulty, 
               &m->phasesToDefeat, 
               &m->damageDealt, 
               &m->pointsAwarded, 
               &m->canFlee,
               m->description);
        count++;
    }
    fclose(file);
    printf("Loaded %d monster configs.\n", count);
}
void loadAllQuestions(const char* filename) {
    FILE *file = fopen(filename, "r");
    if (!file) { perror("Error opening questions.txt"); exit(1); }
    int lines = 0; char buffer[1024];
    while (fgets(buffer, sizeof(buffer), file)) lines++;
    rewind(file);
    totalQuestionCount = lines;
    globalQuestionPool = (Question*)malloc(sizeof(Question) * totalQuestionCount);
    if (!globalQuestionPool) { printf("Memory fail!\n"); exit(1); }
    int i = 0;
    while (fgets(buffer, sizeof(buffer), file) && i < totalQuestionCount) {
        buffer[strcspn(buffer, "\n")] = 0; Question *q = &globalQuestionPool[i]; q->used = 0;
        char *token = strtok(buffer, ","); q->id = atoi(token);
        token = strtok(NULL, ","); q->difficulty = atoi(token);
        token = strtok(NULL, ","); strncpy(q->questionText, token, MAX_Q_TEXT-1);
        for(int opt=0; opt<5; opt++) { token = strtok(NULL, ","); strncpy(q->options[opt], token, MAX_OPT_TEXT-1); }
        token = strtok(NULL, ","); q->correctIndex = atoi(token);
        token = strtok(NULL, ","); strncpy(q->hintText, token, MAX_HINT_TEXT-1); i++;
    }
    fclose(file);
    printf("Loaded %d questions.\n", totalQuestionCount);
}
void cleanupMemory() { if (globalQuestionPool) free(globalQuestionPool);
                       if (globalDialogues) free(globalDialogues); }
