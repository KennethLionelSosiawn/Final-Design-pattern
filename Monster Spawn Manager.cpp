// Simple Arena Game - Factory, Game Loop, and Singleton patterns
// Build:  g++ -std=c++17 -o arena arena_game.cpp
// Run:    ./arena

#include <algorithm>
#include <iostream>
#include <memory>
#include <random>
#include <string>

// ============================================================
// Random helper
// ============================================================
int randomInt(int minVal, int maxVal) {
    static std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> dist(minVal, maxVal);
    return dist(rng);
}

// ============================================================
// SINGLETON PATTERN: GameManager
// Stores global data: score, kill count, game state
// ============================================================
enum class GameState { Running, Won, GameOver };

class GameManager {
public:
    // Single access point (Meyers singleton, thread-safe in C++11+)
    static GameManager& getInstance() {
        static GameManager instance;
        return instance;
    }

    // Forbid copying so there can only ever be one instance
    GameManager(const GameManager&) = delete;
    GameManager& operator=(const GameManager&) = delete;

    void addScore(int points) { score_ += points; }
    void addKill() { ++killCount_; }
    void setState(GameState s) { state_ = s; }

    int getScore() const { return score_; }
    int getKillCount() const { return killCount_; }
    GameState getState() const { return state_; }
    bool isRunning() const { return state_ == GameState::Running; }

    void reset() {
        score_ = 0;
        killCount_ = 0;
        state_ = GameState::Running;
    }

private:
    GameManager() = default;  // private constructor

    int score_ = 0;
    int killCount_ = 0;
    GameState state_ = GameState::Running;
};

// ============================================================
// Enemy (base class) + Slime, Goblin, Orc
// Each type has a different HP
// ============================================================
class Enemy {
public:
    Enemy(std::string name, int hp, int damage, int scoreValue)
        : name_(std::move(name)), hp_(hp), maxHp_(hp),
          damage_(damage), scoreValue_(scoreValue) {}
    virtual ~Enemy() = default;

    void takeDamage(int amount) { hp_ = std::max(0, hp_ - amount); }
    bool isDead() const { return hp_ <= 0; }

    // Damage dealt to the player (small variation each attack)
    virtual int attack() const { return randomInt(damage_ - 2, damage_ + 2); }

    const std::string& getName() const { return name_; }
    int getHp() const { return hp_; }
    int getMaxHp() const { return maxHp_; }
    int getScoreValue() const { return scoreValue_; }

private:
    std::string name_;
    int hp_;
    int maxHp_;
    int damage_;
    int scoreValue_;
};

class Slime : public Enemy {
public:
    Slime() : Enemy("Slime", 20, 4, 10) {}
};

class Goblin : public Enemy {
public:
    Goblin() : Enemy("Goblin", 35, 8, 25) {}
};

class Orc : public Enemy {
public:
    Orc() : Enemy("Orc", 60, 12, 50) {}
};

// ============================================================
// FACTORY PATTERN: EnemyFactory
// The decision of which monster to build lives here,
// so Game never does `new Slime()` etc. by hand.
// ============================================================
enum class EnemyType { Slime, Goblin, Orc };

class EnemyFactory {
public:
    static std::unique_ptr<Enemy> create(EnemyType type) {
        switch (type) {
            case EnemyType::Slime:  return std::make_unique<Slime>();
            case EnemyType::Goblin: return std::make_unique<Goblin>();
            case EnemyType::Orc:    return std::make_unique<Orc>();
        }
        return nullptr;
    }

    // Weighted random: Slime is common, Orc is rare
    static std::unique_ptr<Enemy> createRandom() {
        int roll = randomInt(1, 100);
        if (roll <= 50) return create(EnemyType::Slime);
        if (roll <= 80) return create(EnemyType::Goblin);
        return create(EnemyType::Orc);
    }
};

// ============================================================
// Player
// ============================================================
enum class PlayerAction { None, Attack, Heal, Skip };

class Player {
public:
    int attack() const { return randomInt(10, 16); }

    // Returns true if healing succeeded
    bool heal() {
        if (potions_ <= 0 || hp_ >= maxHp_) return false;
        --potions_;
        hp_ = std::min(maxHp_, hp_ + randomInt(20, 30));
        return true;
    }

    void takeDamage(int amount) { hp_ = std::max(0, hp_ - amount); }
    bool isDead() const { return hp_ <= 0; }

    int getHp() const { return hp_; }
    int getMaxHp() const { return maxHp_; }
    int getPotions() const { return potions_; }
    void addPotion() { ++potions_; }

private:
    int hp_ = 100;
    int maxHp_ = 100;
    int potions_ = 3;
};

// ============================================================
// GAME LOOP PATTERN: Game
// Each iteration:  Input -> Update -> Render -> repeat
// ============================================================
class Game {
public:
    void run() {
        auto& gm = GameManager::getInstance();
        gm.reset();

        spawnEnemy();  // first monster
        render();      // first frame

        while (gm.isRunning()) {
            processInput();  // 1. Input
            update();        // 2. Update
            render();        // 3. Render
        }

        showResult();
    }

private:
    static constexpr int TARGET_KILLS = 10;  // win condition
    static constexpr int KILLS_PER_POTION = 5;  // bonus potion every N kills

    Player player_;
    std::unique_ptr<Enemy> enemy_;
    PlayerAction action_ = PlayerAction::None;
    std::string log_;

    // ---------- INPUT ----------
    void processInput() {
        action_ = PlayerAction::None;
        while (action_ == PlayerAction::None) {
            std::cout << "\nChoose action: [1] Attack  [2] Heal  [3] Skip > ";
            std::string line;
            if (!std::getline(std::cin, line)) {  // EOF -> quit
                GameManager::getInstance().setState(GameState::GameOver);
                action_ = PlayerAction::Skip;
                return;
            }
            if (line == "1") action_ = PlayerAction::Attack;
            else if (line == "2") action_ = PlayerAction::Heal;
            else if (line == "3") action_ = PlayerAction::Skip;
            else std::cout << "Invalid input, please enter 1, 2, or 3.\n";
        }
    }

    // ---------- UPDATE ----------
    void update() {
        auto& gm = GameManager::getInstance();
        if (!gm.isRunning()) return;

        log_.clear();

        // Player action
        switch (action_) {
            case PlayerAction::Attack: {
                int dmg = player_.attack();
                enemy_->takeDamage(dmg);
                log_ += "You hit " + enemy_->getName() + " for " + std::to_string(dmg) + " damage.\n";
                break;
            }
            case PlayerAction::Heal:
                if (player_.heal()) log_ += "You drink a potion and recover HP.\n";
                else log_ += "Heal failed (no potions left or HP is full)!\n";
                break;
            case PlayerAction::Skip:
                log_ += "You skip your turn.\n";
                break;
            default: break;
        }

        // Check monster HP -> update score / kill count
        if (enemy_->isDead()) {
            gm.addScore(enemy_->getScoreValue());
            gm.addKill();
            log_ += enemy_->getName() + " defeated! +" +
                    std::to_string(enemy_->getScoreValue()) + " score.\n";
            enemy_.reset();

            // Reward: +1 potion every KILLS_PER_POTION kills
            if (gm.getKillCount() % KILLS_PER_POTION == 0) {
                player_.addPotion();
                log_ += "Bonus! You found 1 extra potion.\n";
            }

            if (gm.getKillCount() >= TARGET_KILLS) {
                gm.setState(GameState::Won);
                return;
            }
            spawnEnemy();  // next monster appears
            log_ += "A new " + enemy_->getName() + " appears!\n";
            return;
        }

        // Monster counter-attack
        int dmg = enemy_->attack();
        player_.takeDamage(dmg);
        log_ += enemy_->getName() + " hits you for " + std::to_string(dmg) + " damage.\n";

        if (player_.isDead()) gm.setState(GameState::GameOver);
    }

    // ---------- RENDER ----------
    void render() const {
        auto& gm = GameManager::getInstance();
        std::cout << "\n==============================\n";
        if (!log_.empty()) std::cout << log_ << "------------------------------\n";

        std::cout << "Score: " << gm.getScore()
                  << " | Kills: " << gm.getKillCount() << "/" << TARGET_KILLS << "\n";
        std::cout << "Player  HP: " << bar(player_.getHp(), player_.getMaxHp())
                  << " " << player_.getHp() << "/" << player_.getMaxHp()
                  << "  (Potions: " << player_.getPotions() << ")\n";
        if (enemy_) {
            std::cout << enemy_->getName() << " HP: "
                      << bar(enemy_->getHp(), enemy_->getMaxHp()) << " "
                      << enemy_->getHp() << "/" << enemy_->getMaxHp() << "\n";
        }
        std::cout << "==============================\n";
    }

    // ---------- Helpers ----------
    void spawnEnemy() { enemy_ = EnemyFactory::createRandom(); }

    static std::string bar(int cur, int max, int width = 20) {
        int filled = (max > 0) ? cur * width / max : 0;
        return "[" + std::string(filled, '#') + std::string(width - filled, '-') + "]";
    }

    void showResult() const {
        auto& gm = GameManager::getInstance();
        std::cout << "\n";
        if (gm.getState() == GameState::Won)
            std::cout << "*** YOU WIN! You cleared the arena! ***\n";
        else
            std::cout << "*** GAME OVER ***\n";
        std::cout << "Final Score: " << gm.getScore()
                  << " | Total Kills: " << gm.getKillCount() << "\n";
    }
};

// ============================================================
// main
// ============================================================
int main() {
    std::cout << "=== ARENA GAME ===\n";
    std::cout << "Defeat " << 10 << " monsters to win. Good luck!\n";
    Game game;
    game.run();
    return 0;
}