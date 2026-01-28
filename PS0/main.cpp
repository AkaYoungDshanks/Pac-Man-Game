// Student Name: [Your Name]
#include <SFML/Audio.hpp>
#include <SFML/Graphics.hpp>
#include <algorithm>
#include <cstdint>
#include <cmath>
#include <optional>
#include <random>
#include <string>
#include <vector>
 
int main()
{
    // Create the main window
    sf::RenderWindow window(sf::VideoMode({1200, 800}), "SFML Interactive Game");
    window.setFramerateLimit(60);
    
    sf::Clock clock;

    // Main player sprite (use sprite image)
    sf::Texture playerTexture;
    if (!playerTexture.loadFromFile("./sprite.png")) {
        return 1;
    }

    sf::Texture enemyTexture;
    const bool enemyTextureLoaded = enemyTexture.loadFromFile("./sprite_2.png");

    sf::Texture winTexture;
    if (!winTexture.loadFromFile("./win.jpg")) {
        return 1;
    }

    sf::Sprite player(playerTexture);

    const sf::FloatRect localBounds = player.getLocalBounds();
    player.setOrigin({localBounds.position.x + (localBounds.size.x / 2.0f),
                      localBounds.position.y + (localBounds.size.y / 2.0f)});
    player.setScale({0.25f, 0.25f});

    sf::Vector2f playerPos = {600.0f, 400.0f};
    sf::Vector2f playerVel = {0.0f, 0.0f};
    const float playerAccel = 1400.0f;
    const float playerMaxSpeed = 500.0f;
    const float playerDampingPerSecond = 7.0f;

    const sf::Vector2f playerStartPos = playerPos;

    sf::Sprite enemy(enemyTextureLoaded ? enemyTexture : playerTexture);
    enemy.setOrigin(player.getOrigin());
    enemy.setScale(player.getScale());
    if (!enemyTextureLoaded) {
        enemy.setColor(sf::Color(255, 80, 80));
    }
    sf::Vector2f enemyPos = {200.0f, 200.0f};
    const sf::Vector2f enemyStartPos = enemyPos;
    const float enemySpeed = 230.0f;

    int score = 0;

    sf::SoundBuffer collectBuffer;
    if (!collectBuffer.loadFromFile("./collect.wav")) {
        return 1;
    }
    sf::Sound collectSound(collectBuffer);

    sf::Music fireworkMusic;
    bool fireworkMusicLoaded = fireworkMusic.openFromFile("./firework.ogg");
    if (!fireworkMusicLoaded) {
        fireworkMusicLoaded = fireworkMusic.openFromFile("./fireworks-12-419031.ogg");
    }

    enum class GameState {
        Playing,
        Won
    };
    GameState state = GameState::Playing;

    struct Coin {
        sf::CircleShape shape;
        bool eaten;
    };

    std::vector<Coin> coins;
    coins.reserve(64);
    const int gridCols = 10;
    const int gridRows = 6;
    const float coinRadius = 10.0f;
    const float marginX = 120.0f;
    const float marginY = 120.0f;
    const float stepX = ((float)window.getSize().x - (2.0f * marginX)) / (float)(gridCols - 1);
    const float stepY = ((float)window.getSize().y - (2.0f * marginY)) / (float)(gridRows - 1);

    for (int r = 0; r < gridRows; ++r) {
        for (int c = 0; c < gridCols; ++c) {
            const sf::Vector2f coinPos = {marginX + (stepX * (float)c), marginY + (stepY * (float)r)};
            Coin coin;
            coin.shape.setRadius(coinRadius);
            coin.shape.setOrigin({coinRadius, coinRadius});
            coin.shape.setFillColor(sf::Color(255, 215, 0));
            coin.shape.setPosition(coinPos);
            coin.eaten = false;
            coins.push_back(coin);
        }
    }

    auto resetGame = [&]() {
        score = 0;
        playerPos = playerStartPos;
        playerVel = {0.0f, 0.0f};
        enemyPos = enemyStartPos;
        for (auto& coin : coins) {
            coin.eaten = false;
        }
        if (fireworkMusicLoaded) {
            fireworkMusic.stop();
        }
        player.setPosition(playerPos);
        enemy.setPosition(enemyPos);
        state = GameState::Playing;
    };

    sf::Sprite winSprite(winTexture);

    auto updateWinSpriteScale = [&]() {
        const sf::Vector2u ws = window.getSize();
        const sf::Vector2u ts = winTexture.getSize();
        const float sx = (ts.x > 0) ? ((float)ws.x / (float)ts.x) : 1.0f;
        const float sy = (ts.y > 0) ? ((float)ws.y / (float)ts.y) : 1.0f;
        winSprite.setScale({sx, sy});
        winSprite.setPosition({0.0f, 0.0f});
    };
    updateWinSpriteScale();

    struct Particle {
        sf::CircleShape shape;
        sf::Vector2f vel;
        float lifetime;
        float maxLifetime;
    };
    std::vector<Particle> fireworks;
    fireworks.reserve(3000);

    std::random_device rd;
    std::mt19937 rng(rd());

    float fireworkSpawnTimer = 0.0f;

    auto spawnFirework = [&](sf::Vector2f pos) {
        std::uniform_real_distribution<float> angleDist(0.0f, 6.2831853f);
        std::uniform_real_distribution<float> speedDist(140.0f, 420.0f);
        std::uniform_int_distribution<int> colorDist(80, 255);
        std::uniform_int_distribution<int> countDist(80, 140);

        const int count = countDist(rng);
        for (int i = 0; i < count; ++i) {
            Particle p;
            p.shape.setRadius(3.0f);
            p.shape.setOrigin({3.0f, 3.0f});
            p.shape.setPosition(pos);
            p.shape.setFillColor(sf::Color(static_cast<std::uint8_t>(colorDist(rng)),
                                           static_cast<std::uint8_t>(colorDist(rng)),
                                           static_cast<std::uint8_t>(colorDist(rng)),
                                           static_cast<std::uint8_t>(255)));

            const float a = angleDist(rng);
            const float s = speedDist(rng);
            p.vel = {std::cos(a) * s, std::sin(a) * s};
            p.maxLifetime = 1.4f;
            p.lifetime = p.maxLifetime;
            fireworks.push_back(p);
        }
    };

    // Additional feature: camera view follows the sprite and supports mouse-wheel zoom.
    sf::View view(sf::FloatRect({0.0f, 0.0f}, sf::Vector2f(window.getSize())));
    sf::Vector2f baseViewSize = view.getSize();
    float zoom = 1.0f;
    
    // Start the game loop
    while (window.isOpen())
    {
        float deltaTime = clock.restart().asSeconds();
        deltaTime = std::min(deltaTime, 0.05f);
        
        // Process events
        while (const std::optional event = window.pollEvent())
        {
            // Close window
            if (event->is<sf::Event::Closed>())
                window.close();

            if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
                if (key->code == sf::Keyboard::Key::R) {
                    resetGame();
                }
            }

            if (const auto* wheel = event->getIf<sf::Event::MouseWheelScrolled>()) {
                if (wheel->delta > 0.0f) {
                    zoom *= 0.9f;
                } else if (wheel->delta < 0.0f) {
                    zoom *= 1.1f;
                }
                zoom = std::clamp(zoom, 0.5f, 2.5f);
            }

            if (const auto* resized = event->getIf<sf::Event::Resized>()) {
                const sf::Vector2f newSize = {(float)resized->size.x, (float)resized->size.y};
                baseViewSize = newSize;
                view.setSize(baseViewSize * zoom);
                updateWinSpriteScale();
            }
        }

        if (state == GameState::Won) {
            fireworkSpawnTimer -= deltaTime;
            if (fireworkSpawnTimer <= 0.0f) {
                std::uniform_real_distribution<float> xDist(0.1f * (float)window.getSize().x, 0.9f * (float)window.getSize().x);
                std::uniform_real_distribution<float> yDist(0.1f * (float)window.getSize().y, 0.6f * (float)window.getSize().y);
                spawnFirework({xDist(rng), yDist(rng)});
                fireworkSpawnTimer = 0.55f;
            }

            const sf::Vector2f gravity = {0.0f, 380.0f};
            for (auto it = fireworks.begin(); it != fireworks.end();) {
                it->lifetime -= deltaTime;
                it->vel += gravity * deltaTime;
                it->shape.move(it->vel * deltaTime);

                const float t = (it->maxLifetime > 0.0f) ? (it->lifetime / it->maxLifetime) : 0.0f;
                const int alphaInt = std::clamp((int)(255.0f * t), 0, 255);
                const sf::Color c = it->shape.getFillColor();
                it->shape.setFillColor(sf::Color(c.r, c.g, c.b, static_cast<std::uint8_t>(alphaInt)));

                if (it->lifetime <= 0.0f) {
                    it = fireworks.erase(it);
                } else {
                    ++it;
                }
            }

            window.setView(window.getDefaultView());
            window.clear(sf::Color::Black);
            window.draw(winSprite);
            for (const auto& p : fireworks) {
                window.draw(p.shape);
            }
            window.setTitle("SFML Pac-Man | You Win! (Press R to restart)");
            window.display();
            continue;
        }

        // Handle keyboard input for player movement (continuous)
        sf::Vector2f inputDir = {0.0f, 0.0f};
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up) ||
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W)) {
            inputDir.y -= 1.0f;
        }
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down) ||
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S)) {
            inputDir.y += 1.0f;
        }
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left) ||
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A)) {
            inputDir.x -= 1.0f;
        }
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right) ||
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D)) {
            inputDir.x += 1.0f;
        }

        const float inputLen = std::sqrt((inputDir.x * inputDir.x) + (inputDir.y * inputDir.y));
        if (inputLen > 0.0f) {
            inputDir /= inputLen;
            playerVel += inputDir * (playerAccel * deltaTime);
        } else {
            const float damping = std::exp(-playerDampingPerSecond * deltaTime);
            playerVel *= damping;
        }

        const float speed = std::sqrt((playerVel.x * playerVel.x) + (playerVel.y * playerVel.y));
        if (speed > playerMaxSpeed) {
            playerVel *= (playerMaxSpeed / speed);
        }

        playerPos += playerVel * deltaTime;

        if (speed > 1.0f) {
            const float angleDeg = std::atan2(playerVel.y, playerVel.x) * 180.0f / 3.14159265f;
            player.setRotation(sf::degrees(angleDeg + 90.0f));
        }

        // Wrap-around at window edges (Pac-Man style).
        player.setPosition(playerPos);
        const sf::FloatRect pb = player.getGlobalBounds();
        const float halfW = pb.size.x / 2.0f;
        const float halfH = pb.size.y / 2.0f;
        const float width = (float)window.getSize().x;
        const float height = (float)window.getSize().y;
        if (playerPos.x < -halfW) playerPos.x = width + halfW;
        if (playerPos.x > width + halfW) playerPos.x = -halfW;
        if (playerPos.y < -halfH) playerPos.y = height + halfH;
        if (playerPos.y > height + halfH) playerPos.y = -halfH;
        player.setPosition(playerPos);
        const float eatDist = halfW + coinRadius;
        const float eatDist2 = eatDist * eatDist;
        for (auto& coin : coins) {
            if (coin.eaten) {
                continue;
            }
            const sf::Vector2f coinPos = coin.shape.getPosition();
            const sf::Vector2f d = playerPos - coinPos;
            const float dist2 = (d.x * d.x) + (d.y * d.y);
            if (dist2 <= eatDist2) {
                coin.eaten = true;
                score += 1;
                collectSound.stop();
                collectSound.play();
            }
        }

        const bool allCoinsEaten = std::all_of(coins.begin(), coins.end(), [](const Coin& c) { return c.eaten; });
        if (allCoinsEaten) {
            state = GameState::Won;
            fireworks.clear();
            fireworkSpawnTimer = 0.0f;
            spawnFirework({0.5f * (float)window.getSize().x, 0.35f * (float)window.getSize().y});
            if (fireworkMusicLoaded) {
                fireworkMusic.stop();
                fireworkMusic.play();
            }
        }

        const sf::Vector2f toPlayer = playerPos - enemyPos;
        const float toPlayerLen = std::sqrt((toPlayer.x * toPlayer.x) + (toPlayer.y * toPlayer.y));
        if (toPlayerLen > 0.001f) {
            const sf::Vector2f dir = toPlayer / toPlayerLen;
            enemyPos += dir * (enemySpeed * deltaTime);
        }

        enemy.setPosition(enemyPos);
        const sf::FloatRect eb = enemy.getGlobalBounds();
        const float eHalfW = eb.size.x / 2.0f;
        const float eHalfH = eb.size.y / 2.0f;
        if (enemyPos.x < -eHalfW) enemyPos.x = width + eHalfW;
        if (enemyPos.x > width + eHalfW) enemyPos.x = -eHalfW;
        if (enemyPos.y < -eHalfH) enemyPos.y = height + eHalfH;
        if (enemyPos.y > height + eHalfH) enemyPos.y = -eHalfH;
        enemy.setPosition(enemyPos);

        const sf::Vector2f dPE = playerPos - enemyPos;
        const float dist2PE = (dPE.x * dPE.x) + (dPE.y * dPE.y);
        const float playerRadius = std::min(pb.size.x, pb.size.y) / 2.0f;
        const float enemyRadius = std::min(eb.size.x, eb.size.y) / 2.0f;
        const float hitDist = playerRadius + enemyRadius;
        if (dist2PE <= hitDist * hitDist) {
            resetGame();
        }

        window.setTitle("SFML Pac-Man | Score: " + std::to_string(score));

        view.setCenter(playerPos);
        view.setSize(baseViewSize * zoom);
        window.setView(view);
        
        // Clear screen
        window.clear(sf::Color::Black);

        for (const auto& coin : coins) {
            if (!coin.eaten) {
                window.draw(coin.shape);
            }
        }

        window.draw(enemy);

        // Draw player sprite
        window.draw(player);
        
        // Update the window
        window.display();
    }
    
    return 0;
}
