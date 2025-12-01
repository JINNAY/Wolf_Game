// game.c
#include "raylib.h"
#include <stdio.h>
#include <stdbool.h>
#include <math.h>

#define MAX_ENEMIES 64

typedef struct Animation {
    Texture2D texture;
    int frameCount;
    float frameWidth;
    float frameHeight;
    int currentFrame;
    float timer;
    float frameTime;
    bool loop;
    bool playing;
} Animation;

typedef struct Enemy {
    Vector2 pos;
    int health;
    bool alive;            // logical alive (still fighting)
    bool dying;            // death animation playing
    float radius;
    float speed;
    float attackCooldown;
    float attackTimer;

    Animation idleAnim;
    Animation walkAnim;
    Animation attackAnim;
    Animation deathAnim;
    Animation *currentAnim;
} Enemy;

/*** Animation helpers ***/
void InitAnimation(Animation *anim, const char *path, float frameTime, bool loop)
{
    anim->texture = LoadTexture(path);

    if (anim->texture.id == 0)
    {
        printf("ERROR: Could not load %s\n", path);
        anim->frameCount = 1;
        anim->frameWidth  = 0;
        anim->frameHeight = 0;
        anim->currentFrame = 0;
        anim->timer = 0;
        anim->frameTime = frameTime;
        anim->loop = loop;
        anim->playing = false;
        return;
    }

    anim->frameHeight = anim->texture.height;
    anim->frameCount = anim->texture.width / anim->texture.height;
    anim->frameWidth  = anim->texture.height;

    anim->currentFrame = 0;
    anim->timer = 0;
    anim->frameTime = frameTime;
    anim->loop = loop;
    anim->playing = true;
}

void PlayAnimation(Animation *anim)
{
    if (!anim) return;
    anim->playing = true;
    anim->currentFrame = 0;
    anim->timer = 0;
}

void StopAnimation(Animation *anim)
{
    if (!anim) return;
    anim->playing = false;
    anim->currentFrame = 0;
    anim->timer = 0;
}

void UpdateAnimation(Animation *anim)
{
    if (!anim || !anim->playing) return;

    anim->timer += GetFrameTime();
    if (anim->timer >= anim->frameTime)
    {
        anim->timer -= anim->frameTime;
        anim->currentFrame++;

        if (anim->currentFrame >= anim->frameCount)
        {
            if (anim->loop)
                anim->currentFrame = 0;
            else {
                anim->currentFrame = anim->frameCount - 1;
                anim->playing = false;
            }
        }
    }
}

/*** Wave spawn helper ***/
void SpawnWave(Enemy enemies[], int *enemyCount, int wave,
               Animation *eIdle, Animation *eWalk, Animation *eAttack, Animation *eDeath)
{
    int count = 2 + wave * 2; // increase by 2 per wave
    if (count > MAX_ENEMIES) count = MAX_ENEMIES;
    *enemyCount = count;

    for (int i = 0; i < *enemyCount; i++)
    {
        enemies[i].pos = (Vector2){ (float)GetRandomValue(100, 980), (float)GetRandomValue(260, 700) };
        enemies[i].health = 30 + wave * 10;
        enemies[i].alive = true;
        enemies[i].dying = false;
        enemies[i].radius = 28.0f;
        enemies[i].speed = 50.0f + wave * 6.0f;
        enemies[i].attackCooldown = 1.0f + (wave * 0.05f);
        enemies[i].attackTimer = 0.0f; // start fresh

        // Store animation data (copies texture, frameCount, frameWidth, etc.)
        enemies[i].idleAnim = *eIdle;
        enemies[i].walkAnim = *eWalk;
        enemies[i].attackAnim = *eAttack;
        enemies[i].deathAnim = *eDeath;

        // Reset animation playback state for each enemy
        enemies[i].idleAnim.currentFrame = 0;
        enemies[i].idleAnim.timer = 0;
        enemies[i].idleAnim.playing = true;

        enemies[i].walkAnim.currentFrame = 0;
        enemies[i].walkAnim.timer = 0;
        enemies[i].walkAnim.playing = false;

        enemies[i].attackAnim.currentFrame = 0;
        enemies[i].attackAnim.timer = 0;
        enemies[i].attackAnim.playing = false;

        enemies[i].deathAnim.currentFrame = 0;
        enemies[i].deathAnim.timer = 0;
        enemies[i].deathAnim.playing = false;

        enemies[i].currentAnim = &enemies[i].idleAnim;
    }
}

int main(void)
{
    // Window
    const int screenW = 1080;
    const int screenH = 800;
    InitWindow(screenW, screenH, "Combat with Skeleton Enemies + Waves (Player Wolf Death & Game Over)");
    SetTargetFPS(60);

    // PLAYER ANIMATIONS
    Animation playerIdle, playerWalk, atk1, atk2, atk3, playerDeath;
    InitAnimation(&playerIdle,  "assets/Idle.png",     0.12f, true);
    InitAnimation(&playerWalk,  "assets/walk.png",     0.08f, true);
    InitAnimation(&atk1,        "assets/Attack_1.png", 0.07f, false);
    InitAnimation(&atk2,        "assets/Attack_2.png", 0.07f, false);
    InitAnimation(&atk3,        "assets/Attack_3.png", 0.07f, false);
    InitAnimation(&playerDeath, "assets/wolfDead.png", 0.10f, false); // wolf death (provided)

    // ENEMY (skeleton) animations
    Animation enemyIdle, enemyWalk, enemyAttack, enemyDeath;
    InitAnimation(&enemyIdle,   "assets/skeIdle.png",      0.12f, true); // skeleton idle
    InitAnimation(&enemyWalk,   "assets/skeWalk.png",      0.10f, true); // skeleton walk
    InitAnimation(&enemyAttack, "assets/skeAttack_1.png",   0.09f, false); // skeleton attack
    InitAnimation(&enemyDeath,  "assets/skeDead.png",      0.12f, false); // skeleton death

    // Background (optional)
    Texture2D background = LoadTexture("assets/terrace.png");

    // Player state
    Vector2 playerPos = { 540.0f, 400.0f };
    float playerSpeed = 200.0f;
    bool facingRight = true;

    int maxHealth = 100;
    int health = 100;

    // Player attack/combo
    bool playerAttacking = false;
    int attackPhase = 0;

    // Player state: death & game over
    bool playerDead = false;
    bool gameOver = false;

    // Attack hitbox
    Rectangle attackHitbox = {0};

    // Enemies & waves
    Enemy enemies[MAX_ENEMIES];
    int enemyCount = 0;
    int currentWave = 1; // use 1-based wave numbers
    float waveTimer = 0.0f;
    int enemiesAlive = 0;

    // start first wave
    SpawnWave(enemies, &enemyCount, currentWave, &enemyIdle, &enemyWalk, &enemyAttack, &enemyDeath);

    bool debugHitbox = false;

    // Main loop
    while (!WindowShouldClose())
    {
        float dt = GetFrameTime();

        // Input: toggle debug
        if (IsKeyPressed(KEY_H)) debugHitbox = !debugHitbox;

        // If gameOver, allow restart
        if (gameOver && IsKeyPressed(KEY_R))
        {
            // reset everything
            playerDead = false;
            gameOver = false;
            health = maxHealth;
            playerPos = (Vector2){540.0f, 400.0f};
            playerAttacking = false;
            attackPhase = 0;
            facingRight = true;
            currentWave = 1;
            waveTimer = 0.0f;

            // reset player animations
            PlayAnimation(&playerIdle);
            StopAnimation(&playerWalk);
            StopAnimation(&atk1);
            StopAnimation(&atk2);
            StopAnimation(&atk3);
            StopAnimation(&playerDeath);

            // ensure shared enemy base anims are in a good state
            PlayAnimation(&enemyIdle);
            StopAnimation(&enemyWalk);
            StopAnimation(&enemyAttack);
            StopAnimation(&enemyDeath);

            SpawnWave(enemies, &enemyCount, currentWave, &enemyIdle, &enemyWalk, &enemyAttack, &enemyDeath);
        }

        // Movement & attack input only if not dead and not gameOver
        if (!playerDead && !gameOver)
        {
            bool moving = false;
            if (IsKeyDown(KEY_A)) { playerPos.x -= playerSpeed * dt; moving = true; facingRight = false; }
            if (IsKeyDown(KEY_D)) { playerPos.x += playerSpeed * dt; moving = true; facingRight = true; }
            if (IsKeyDown(KEY_W)) { playerPos.y -= playerSpeed * dt; moving = true; }
            if (IsKeyDown(KEY_S)) { playerPos.y += playerSpeed * dt; moving = true; }

            // Player Attack Input (space)
            if (IsKeyPressed(KEY_SPACE) && !playerAttacking)
            {
                playerAttacking = true;
                attackPhase = 0;
                PlayAnimation(&atk1);
            }

            // Choose and update player animation
            if (playerAttacking)
            {
                if (attackPhase == 0)
                {
                    UpdateAnimation(&atk1);
                    if (!atk1.playing) { attackPhase = 1; PlayAnimation(&atk2); }
                }
                else if (attackPhase == 1)
                {
                    UpdateAnimation(&atk2);
                    if (!atk2.playing) { attackPhase = 2; PlayAnimation(&atk3); }
                }
                else if (attackPhase == 2)
                {
                    UpdateAnimation(&atk3);
                    if (!atk3.playing) { playerAttacking = false; }
                }
            }
            else if (moving)
            {
                if (!playerWalk.playing) PlayAnimation(&playerWalk);
                UpdateAnimation(&playerWalk);
                StopAnimation(&playerIdle);
            }
            else
            {
                if (!playerIdle.playing) PlayAnimation(&playerIdle);
                UpdateAnimation(&playerIdle);
                StopAnimation(&playerWalk);
            }
        }
        else
        {
            // If the player is dead, progress the death animation and set game over when finished.
            if (playerDead)
            {
                UpdateAnimation(&playerDeath);
                if (!playerDeath.playing)
                {
                    gameOver = true;
                }
            }
        }

        // Build attack hitbox if attacking (but only matters if not dead)
        attackHitbox = (Rectangle){0};
        if (!playerDead && playerAttacking)
        {
            float size = 45.0f;
            attackHitbox.width = 80.0f;
            attackHitbox.height = 60.0f;
            attackHitbox.y = playerPos.y - 25.0f;

            if (facingRight)
                attackHitbox.x = playerPos.x + size;
            else
                attackHitbox.x = playerPos.x - size - attackHitbox.width;
        }

        // Update enemies
        enemiesAlive = 0;
        for (int i = 0; i < enemyCount; i++)
        {
            Enemy *e = &enemies[i];

            if (!e->alive && !e->dying) continue; // fully removed / not present

            // If enemy is logically dead and death anim finished, mark as removed
            if (!e->alive && e->dying)
            {
                // update death anim
                e->currentAnim = &e->deathAnim;
                UpdateAnimation(&e->deathAnim);
                // when death anim finished, mark dying false so it won't be processed further
                if (!e->deathAnim.playing)
                {
                    e->dying = false;
                    // this enemy is now effectively removed (alive == false and dying == false)
                }
                continue;
            }

            // Alive enemy logic
            if (e->alive)
            {
                enemiesAlive++;

                float dx = playerPos.x - e->pos.x;
                float dy = playerPos.y - e->pos.y;
                float dist = sqrtf(dx*dx + dy*dy);

                // Move toward player if not in attack range
                if (dist > 48.0f)
                {
                    Vector2 dir = { dx, dy };
                    float len = sqrtf(dir.x*dir.x + dir.y*dir.y);
                    if (len != 0.0f) { dir.x /= len; dir.y /= len; }
                    e->pos.x += dir.x * e->speed * dt;
                    e->pos.y += dir.y * e->speed * dt;

                    // switch to walk animation only when needed (do not restart every frame)
                    if (e->currentAnim != &e->walkAnim)
                    {
                        e->currentAnim = &e->walkAnim;
                        PlayAnimation(&e->walkAnim);
                    }
                }
                else
                {
                    // In attack range: attack when cooldown ready
                    e->attackTimer += dt;
                    if (e->attackTimer >= e->attackCooldown)
                    {
                        // switch to attack animation (only restart when switching)
                        if (e->currentAnim != &e->attackAnim)
                        {
                            e->currentAnim = &e->attackAnim;
                            PlayAnimation(&e->attackAnim);
                        }

                        // damage player (instant)
                        if (!playerDead) // don't keep punching a dead player
                        {
                            health -= 8;
                            if (health <= 0 && !playerDead)
                            {
                                health = 0;
                                playerDead = true;
                                // start player death animation
                                PlayAnimation(&playerDeath);
                            }
                        }

                        e->attackTimer = 0.0f;
                    }
                }

                // Check if player attack hits enemy
                if (!playerDead && playerAttacking && CheckCollisionCircleRec(e->pos, e->radius, attackHitbox))
                {
                    // damage and hit reaction
                    e->health -= 25;
                    if (e->health <= 0)
                    {
                        e->alive = false;
                        e->dying = true;
                        // start death animation for this enemy (only if not already playing)
                        if (e->currentAnim != &e->deathAnim)
                        {
                            e->currentAnim = &e->deathAnim;
                            PlayAnimation(&e->deathAnim);
                        }
                        // note: removal handled by death animation finishing above
                    }
                }

                // Ensure the idle animation is used when not walking/attacking
                if (e->currentAnim == NULL)
                {
                    e->currentAnim = &e->idleAnim;
                    PlayAnimation(&e->idleAnim);
                }

                // Update the current animation for this enemy
                if (e->currentAnim)
                    UpdateAnimation(e->currentAnim);
            }
        }

        // Spawn next wave when all enemies finished (no alive)
        if (enemiesAlive == 0 && !playerDead && !gameOver)
        {
            waveTimer += dt;
            if (waveTimer > 1.5f)
            {
                currentWave++;
                SpawnWave(enemies, &enemyCount, currentWave, &enemyIdle, &enemyWalk, &enemyAttack, &enemyDeath);
                waveTimer = 0.0f;
            }
        }

        // Boundaries
        if (playerPos.x < 0) playerPos.x = 0;
        if (playerPos.y < 250) playerPos.y = 250;
        if (playerPos.x > screenW) playerPos.x = screenW;
        if (playerPos.y > screenH) playerPos.y = screenH;

        // DRAW
        BeginDrawing();
            ClearBackground(RAYWHITE);

            // Background (scaled)
            if (background.id != 0)
                DrawTexturePro(background,
                               (Rectangle){ 0, 0, (float)background.width, (float)background.height },
                               (Rectangle){ 0, 0, (float)screenW, (float)screenH },
                               (Vector2){0,0}, 0.0f, WHITE);

            // Draw enemies
            for (int i = 0; i < enemyCount; i++)
            {
                Enemy *e = &enemies[i];
                if (!e->alive && !e->dying) continue; // skip fully removed

                Animation *a = e->currentAnim;
                if (!a) continue;

                Rectangle src = {
                    (float)(a->currentFrame) * a->frameWidth,
                    0,
                    a->frameWidth,
                    a->frameHeight
                };

                Vector2 drawPos = {
                    e->pos.x - a->frameWidth/2,
                    e->pos.y - a->frameHeight/2
                };

                // Flip skeleton to face the player
                bool skeletonFacingRight = (playerPos.x > e->pos.x);
                if (!skeletonFacingRight)
                {
                    src.width = -src.width;
                    src.x += a->frameWidth;
                }

                DrawTextureRec(a->texture, src, drawPos, WHITE);

                // draw debug/health only if alive
                if (e->alive)
                {
                    if (debugHitbox)
                    {
                        DrawCircleLines((int)e->pos.x, (int)e->pos.y, e->radius, BLACK);
                    }

                    // HP bar
                    DrawRectangle((int)(e->pos.x - 22), (int)(e->pos.y - e->radius - 12), 44, 7, BLACK);
                    float hpPct = (e->health / (float)(30 + currentWave*10));
                    if (hpPct < 0) hpPct = 0;
                    DrawRectangle((int)(e->pos.x - 20), (int)(e->pos.y - e->radius - 10), (int)(40 * hpPct), 5, GREEN);
                }
            }

            // Draw attack hitbox debug
            if (debugHitbox && playerAttacking && !playerDead)
            {
                DrawRectangleLines((int)attackHitbox.x, (int)attackHitbox.y, (int)attackHitbox.width, (int)attackHitbox.height, BLUE);
            }

            // Decide which player animation to draw
            Animation *playerCurrent = NULL;
            if (playerDead)
                playerCurrent = &playerDeath;
            else if (playerAttacking)
            {
                if (attackPhase == 0) playerCurrent = &atk1;
                else if (attackPhase == 1) playerCurrent = &atk2;
                else playerCurrent = &atk3;
            }
            else
            {
                // Determine if moving currently (simple check on animations playing)
                if (playerWalk.playing) playerCurrent = &playerWalk;
                else playerCurrent = &playerIdle;
            }

            if (playerCurrent)
            {
                Rectangle psrc = {
                    (float)playerCurrent->currentFrame * playerCurrent->frameWidth,
                    0,
                    playerCurrent->frameWidth,
                    playerCurrent->frameHeight
                };

                Vector2 pdraw = {
                    playerPos.x - playerCurrent->frameWidth/2,
                    playerPos.y - playerCurrent->frameHeight/2
                };

                // flip horizontally if facing left and not in death pose (optionally don't flip death)
                if (!facingRight && !playerDead)
                {
                    psrc.width = -psrc.width;
                    psrc.x += playerCurrent->frameWidth;
                }

                DrawTextureRec(playerCurrent->texture, psrc, pdraw, WHITE);
            }

            // UI: Health and wave
            DrawRectangle(20, 20, 200, 15, BLACK);
            DrawRectangle(22, 22, (int)(196 * (health / (float)maxHealth)), 11, RED);
            DrawText(TextFormat("WAVE: %d", currentWave), 20, 50, 22, GOLD);
            DrawText(TextFormat("ENEMIES: %d", enemiesAlive), 20, 80, 18, WHITE);
            DrawText(TextFormat("HP: %d/%d", health, maxHealth), 240, 20, 16, WHITE);

            DrawText(TextFormat("Press H to toggle hitboxes"), 20, 110, 12, GRAY);

            // Game Over overlay
            if (gameOver)
            {
                DrawRectangle(0, 0, screenW, screenH, Fade(BLACK, 0.6f));
                DrawText("GAME OVER", screenW/2 - 150, screenH/2 - 40, 50, RED);
                DrawText("Press R to restart", screenW/2 - 120, screenH/2 + 20, 25, WHITE);
            }

        EndDrawing();
    }

    // Unload textures
    UnloadTexture(background);

    // Unload animation textures (avoid unloading same texture twice)
    UnloadTexture(playerIdle.texture);
    UnloadTexture(playerWalk.texture);
    UnloadTexture(atk1.texture);
    UnloadTexture(atk2.texture);
    UnloadTexture(atk3.texture);
    UnloadTexture(playerDeath.texture);

    UnloadTexture(enemyIdle.texture);
    UnloadTexture(enemyWalk.texture);
    UnloadTexture(enemyAttack.texture);
    UnloadTexture(enemyDeath.texture);

    CloseWindow();
    return 0;
}
