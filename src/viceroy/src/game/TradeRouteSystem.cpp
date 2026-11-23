#include "game/TradeRouteSystem.h"
#include "game/MovementSystem.h"
#include "game/UnitActionSystem.h"
#include "models/Colony.h"
#include "colonize/Map.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <queue>
#include <unordered_set>

namespace Viceroy {

namespace {

bool isMountainTile(const GameState& state, int x, int y) {
    const uint8_t l0 = state.getTile(0, x, y).full;
    const bool isMajorRiver = (l0 & 0xC0) == 0xC0;
    return (l0 & 0x80) != 0 && !isMajorRiver;
}

std::vector<SDL_Point> getAdjacentWaterTiles(const GameState& state, int cx, int cy) {
    std::vector<SDL_Point> water;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0) continue;
            const int nx = cx + dx;
            const int ny = cy + dy;
            if (nx >= 0 && nx < Colonize::MAP_WIDTH && ny >= 0 && ny < Colonize::MAP_HEIGHT) {
                if (MovementSystem::isWaterTile(state, nx, ny)) {
                    water.push_back({nx, ny});
                }
            }
        }
    }
    return water;
}

bool areLandTilesConnected(const GameState& state, int sx, int sy, int tx, int ty) {
    if (sx == tx && sy == ty) return true;
    const uint8_t regA = state.getTile(2, sx, sy).full & 0x0F;
    const uint8_t regB = state.getTile(2, tx, ty).full & 0x0F;
    if (regA != 0 && regB != 0) {
        return regA == regB;
    }

    // Fallback BFS when synthetic maps do not populate continent IDs in Layer 2
    std::vector<uint8_t> visited(Colonize::MAP_WIDTH * Colonize::MAP_HEIGHT, 0);
    std::queue<SDL_Point> q;
    q.push({sx, sy});
    visited[sy * Colonize::MAP_WIDTH + sx] = 1;

    while (!q.empty()) {
        const SDL_Point cur = q.front();
        q.pop();
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0) continue;
                const int nx = cur.x + dx;
                const int ny = cur.y + dy;
                if (nx < 0 || nx >= Colonize::MAP_WIDTH || ny < 0 || ny >= Colonize::MAP_HEIGHT) {
                    continue;
                }
                const int key = ny * Colonize::MAP_WIDTH + nx;
                if (visited[key]) continue;
                if (MovementSystem::isWaterTile(state, nx, ny) || isMountainTile(state, nx, ny)) {
                    continue;
                }
                if (nx == tx && ny == ty) return true;
                visited[key] = 1;
                q.push({nx, ny});
            }
        }
    }
    return false;
}

bool areCoastalWaterBodiesConnected(
    const GameState& state,
    const std::vector<SDL_Point>& starts,
    const std::vector<SDL_Point>& targets,
    bool targetAnySeaLane
) {
    if (starts.empty()) return false;
    if (!targetAnySeaLane && targets.empty()) return false;

    std::vector<uint8_t> isTarget(Colonize::MAP_WIDTH * Colonize::MAP_HEIGHT, 0);
    if (!targetAnySeaLane) {
        for (const auto& t : targets) {
            isTarget[t.y * Colonize::MAP_WIDTH + t.x] = 1;
        }
    }

    std::vector<uint8_t> visited(Colonize::MAP_WIDTH * Colonize::MAP_HEIGHT, 0);
    std::queue<SDL_Point> q;
    for (const auto& s : starts) {
        const int key = s.y * Colonize::MAP_WIDTH + s.x;
        if (targetAnySeaLane && MovementSystem::isSeaLane(state, s.x, s.y)) {
            return true;
        }
        if (!targetAnySeaLane && isTarget[key]) {
            return true;
        }
        if (!visited[key]) {
            visited[key] = 1;
            q.push(s);
        }
    }

    while (!q.empty()) {
        const SDL_Point cur = q.front();
        q.pop();
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0) continue;
                const int nx = cur.x + dx;
                const int ny = cur.y + dy;
                if (nx < 0 || nx >= Colonize::MAP_WIDTH || ny < 0 || ny >= Colonize::MAP_HEIGHT) {
                    continue;
                }
                if (!MovementSystem::isWaterTile(state, nx, ny)) continue;
                const int key = ny * Colonize::MAP_WIDTH + nx;
                if (visited[key]) continue;
                if (targetAnySeaLane && MovementSystem::isSeaLane(state, nx, ny)) {
                    return true;
                }
                if (!targetAnySeaLane && isTarget[key]) {
                    return true;
                }
                visited[key] = 1;
                q.push({nx, ny});
            }
        }
    }
    return false;
}

SDL_Point findNearestReachableSeaLane(
    const GameState& state,
    const Colonize::GameData& gameData,
    const Colonize::UnitData& unit,
    int startX, int startY
) {
    if (startX < 0 || startX >= Colonize::MAP_WIDTH || startY < 0 || startY >= Colonize::MAP_HEIGHT) {
        return {-1, -1};
    }

    std::vector<uint8_t> visited(Colonize::MAP_WIDTH * Colonize::MAP_HEIGHT, 0);
    std::queue<SDL_Point> q;

    const int startKey = startY * Colonize::MAP_WIDTH + startX;
    visited[startKey] = 1;
    q.push({startX, startY});

    while (!q.empty()) {
        const SDL_Point cur = q.front();
        q.pop();
        if (MovementSystem::isSeaLane(state, cur.x, cur.y) &&
            MovementSystem::canTraverse(state, gameData, unit, cur.x, cur.y)) {
            return cur;
        }
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0) continue;
                const int nx = cur.x + dx;
                const int ny = cur.y + dy;
                if (nx < 0 || nx >= Colonize::MAP_WIDTH || ny < 0 || ny >= Colonize::MAP_HEIGHT) {
                    continue;
                }
                const int key = ny * Colonize::MAP_WIDTH + nx;
                if (visited[key]) continue;
                if (!MovementSystem::isWaterTile(state, nx, ny)) continue;
                if (!MovementSystem::canTraverse(state, gameData, unit, nx, ny)) continue;
                visited[key] = 1;
                q.push({nx, ny});
            }
        }
    }

    // Fallback scan for any sea lane tile on the east edge
    for (int y = 0; y < Colonize::MAP_HEIGHT; ++y) {
        for (int x = Colonize::MAP_WIDTH - 1; x >= 0; --x) {
            if (MovementSystem::isSeaLane(state, x, y)) {
                return {x, y};
            }
        }
    }
    return {-1, -1};
}

bool isTradeRouteBoycottExempt(const GameState& state, uint8_t nation) {
    return state.hasFoundingFather(nation, Colonize::FoundingFatherId::JakobFugger);
}

bool isNumericOnly(const std::string& s) {
    if (s.empty()) return false;
    return std::all_of(s.begin(), s.end(), [](unsigned char c) {
        return std::isdigit(c) != 0;
    });
}

bool canUnitLoadCargoIntoHold(
    const Colonize::UnitData& unit,
    int capacity,
    uint8_t cargo
) {
    if (capacity <= 0) return false;
    if (unit.holdsOccupied < capacity) return true;
    const int holdLimit = std::min(6, capacity);
    for (int h = 0; h < holdLimit; ++h) {
        if (unit.cargoHold[h] > 0 && unit.getCargoItem(h) == cargo && unit.cargoHold[h] < 100) {
            return true;
        }
    }
    return false;
}

} // namespace

bool TradeRouteSystem::canAssignUnitToTradeRoute(
    const Colonize::GameData& gameData,
    const Colonize::UnitData& unit
) {
    if (unit.type == 0xFF) return false;
    if (unit.type == static_cast<uint8_t>(Colonize::UnitType::WagonTrain)) {
        return true;
    }
    if (MovementSystem::isNavalUnit(gameData, unit.type)) {
        return Colony::getCarrierCargoCapacity(unit.type, &gameData) > 0;
    }
    return false;
}

bool TradeRouteSystem::isSeaUnit(
    const Colonize::GameData& gameData,
    uint8_t unitType
) {
    return MovementSystem::isNavalUnit(gameData, unitType);
}

bool TradeRouteSystem::isColonyCoastal(
    const GameState& state,
    int colonyIndex
) {
    const auto* col = state.getColony(colonyIndex);
    if (!col) return false;
    return !getAdjacentWaterTiles(state, col->x, col->y).empty();
}

bool TradeRouteSystem::isDestinationReachableForRoute(
    const GameState& state,
    uint8_t nation,
    uint8_t routeType,
    int originStopDest,
    uint16_t candidateDest
) {
    if (routeType == 0) {
        // Land route: Europe is ineligible; candidate must be a same-nation colony reachable by land
        if (candidateDest == Colonize::TRADE_ROUTE_DEST_EUROPE) {
            return false;
        }
        const auto* candCol = state.getColony(candidateDest);
        if (!candCol || candCol->nation != nation) {
            return false;
        }
        if (originStopDest < 0 || originStopDest == Colonize::TRADE_ROUTE_DEST_EUROPE) {
            return true;
        }
        const auto* origCol = state.getColony(originStopDest);
        if (!origCol) return false;
        return areLandTilesConnected(state, origCol->x, origCol->y, candCol->x, candCol->y);
    }

    // Sea route
    if (candidateDest == Colonize::TRADE_ROUTE_DEST_EUROPE) {
        if (originStopDest < 0 || originStopDest == Colonize::TRADE_ROUTE_DEST_EUROPE) {
            return true;
        }
        const auto* origCol = state.getColony(originStopDest);
        if (!origCol) return false;
        auto origWater = getAdjacentWaterTiles(state, origCol->x, origCol->y);
        return areCoastalWaterBodiesConnected(state, origWater, {}, true);
    }

    const auto* candCol = state.getColony(candidateDest);
    if (!candCol || candCol->nation != nation) {
        return false;
    }
    auto candWater = getAdjacentWaterTiles(state, candCol->x, candCol->y);
    if (candWater.empty()) {
        return false;
    }
    if (originStopDest < 0) {
        return true;
    }
    if (originStopDest == Colonize::TRADE_ROUTE_DEST_EUROPE) {
        return areCoastalWaterBodiesConnected(state, candWater, {}, true);
    }
    const auto* origCol = state.getColony(originStopDest);
    if (!origCol) return false;
    auto origWater = getAdjacentWaterTiles(state, origCol->x, origCol->y);
    return areCoastalWaterBodiesConnected(state, origWater, candWater, false);
}

std::vector<uint16_t> TradeRouteSystem::getValidDestinations(
    const GameState& state,
    uint8_t nation,
    uint8_t routeType,
    int originStopDest
) {
    std::vector<uint16_t> result;
    if (routeType == 1 && isDestinationReachableForRoute(state, nation, 1, originStopDest, Colonize::TRADE_ROUTE_DEST_EUROPE)) {
        result.push_back(Colonize::TRADE_ROUTE_DEST_EUROPE);
    }

    const auto& colonies = state.getColonies();
    for (size_t i = 0; i < colonies.size(); ++i) {
        if (colonies[i].nation == nation &&
            isDestinationReachableForRoute(state, nation, routeType, originStopDest, static_cast<uint16_t>(i))) {
            result.push_back(static_cast<uint16_t>(i));
        }
    }
    return result;
}

std::string TradeRouteSystem::formatDestinationName(
    const GameState& state,
    const Colonize::GameData& gameData,
    uint8_t nation,
    uint16_t dest
) {
    if (dest == Colonize::TRADE_ROUTE_DEST_EUROPE) {
        const auto* country = gameData.getCountryByIndex(nation);
        if (country) {
            return country->homePort + " (" + country->name + ")";
        }
        return "Europe";
    }
    const auto* col = state.getColony(dest);
    if (col) {
        return std::string(col->name);
    }
    return "";
}

std::string TradeRouteSystem::generateDefaultRouteName(
    const GameState& state,
    const Colonize::GameData& gameData,
    uint16_t stop0Dest
) {
    std::string baseName = "Trade";
    if (const auto* col = state.getColony(stop0Dest)) {
        baseName = col->name;
    }

    std::vector<std::string> suffixes;
    if (const auto* entry = gameData.getGameEntry("TRADENAMES")) {
        for (const auto& line : entry->lines) {
            std::string txt = line.getPlainText();
            if (!txt.empty() && !isNumericOnly(txt)) {
                suffixes.push_back(txt);
            }
        }
    }
    if (suffixes.empty()) {
        suffixes.push_back("Run");
    }

    const uint16_t count = state.getTradeRouteCount();
    const size_t pickIdx = static_cast<size_t>(std::rand()) % suffixes.size();
    std::string candidate = baseName + " " + suffixes[pickIdx];
    if (candidate.size() > 29) {
        candidate.resize(29);
    }

    bool firstCollision = true;
    while (true) {
        bool duplicate = false;
        for (uint16_t i = 0; i < count; ++i) {
            const auto* r = state.getTradeRoute(i);
            if (r && std::strncmp(r->name, candidate.c_str(), 31) == 0) {
                duplicate = true;
                break;
            }
        }
        if (!duplicate) break;

        if (firstCollision) {
            if (candidate.size() > 29) candidate.resize(29);
            candidate += " A";
            firstCollision = false;
        } else {
            if (candidate.back() < 'Z') {
                candidate.back() = static_cast<char>(candidate.back() + 1);
            } else {
                break;
            }
        }
    }

    return candidate;
}

int TradeRouteSystem::createTradeRoute(
    GameState& state,
    const std::string& name,
    uint8_t routeType,
    uint16_t stop0Dest,
    uint16_t stop1Dest
) {
    const uint16_t count = state.getTradeRouteCount();
    if (count >= Colonize::MAX_TRADE_ROUTES) {
        return -1;
    }

    auto& routes = state.getTradeRoutes();
    auto& route = routes[count];
    std::memset(&route, 0, sizeof(Colonize::TradeRouteData));
    std::strncpy(route.name, name.c_str(), 31);
    route.name[31] = '\0';
    route.type = (routeType != 0) ? 1 : 0;
    route.entries = 2;
    route.entry[0].destination = stop0Dest;
    route.entry[1].destination = stop1Dest;

    state.setTradeRouteCount(static_cast<uint16_t>(count + 1));
    return static_cast<int>(count);
}

bool TradeRouteSystem::deleteTradeRoute(
    GameState& state,
    const Colonize::GameData& gameData,
    int routeIdx
) {
    const int count = static_cast<int>(state.getTradeRouteCount());
    if (routeIdx < 0 || routeIdx >= count) {
        return false;
    }

    // Adjust all units referencing this or higher route indices
    auto& units = state.getUnits();
    for (auto& u : units) {
        if (u.type == 0xFF) continue;
        if (!canAssignUnitToTradeRoute(gameData, u)) continue;
        const int uRoute = u.getTradeRouteIndex();
        if (uRoute == routeIdx) {
            u.setTradeRouteIndex(0);
            u.setTradeRouteStopIndex(0);
            if (u.order == UnitActionSystem::kOrderTradeRoute) {
                u.order = UnitActionSystem::kOrderNone;
            }
        } else if (uRoute > routeIdx) {
            u.setTradeRouteIndex(static_cast<uint8_t>(uRoute - 1));
        }
    }

    auto& routes = state.getTradeRoutes();
    for (int i = routeIdx; i < count - 1; ++i) {
        routes[i] = routes[i + 1];
    }
    std::memset(&routes[count - 1], 0, sizeof(Colonize::TradeRouteData));
    state.setTradeRouteCount(static_cast<uint16_t>(count - 1));
    return true;
}

bool TradeRouteSystem::addStop(
    GameState& state,
    int routeIdx,
    uint16_t dest
) {
    auto* route = state.getTradeRoute(routeIdx);
    if (!route || route->entries >= 4) {
        return false;
    }
    const int idx = route->entries;
    std::memset(&route->entry[idx], 0, sizeof(Colonize::TradeRouteEntry));
    route->entry[idx].destination = dest;
    route->entries++;
    return true;
}

bool TradeRouteSystem::setStopDestination(
    GameState& state,
    int routeIdx,
    int stopIdx,
    uint16_t dest
) {
    auto* route = state.getTradeRoute(routeIdx);
    if (!route || stopIdx < 0 || stopIdx >= static_cast<int>(route->entries)) {
        return false;
    }
    route->entry[stopIdx].destination = dest;
    return true;
}

bool TradeRouteSystem::deleteStop(
    GameState& state,
    const Colonize::GameData& gameData,
    int routeIdx,
    int stopIdx
) {
    auto* route = state.getTradeRoute(routeIdx);
    if (!route || stopIdx < 0 || stopIdx >= static_cast<int>(route->entries)) {
        return false;
    }
    if (route->entries <= 1) {
        return false;
    }

    // Update any units assigned to this route whose stopIdx >= deleted stopIdx
    const int humanNation = state.getHumanPlayerIndex();
    for (auto& u : state.getUnits()) {
        if (u.type == 0xFF) continue;
        if (humanNation >= 0 && u.owner != static_cast<uint8_t>(humanNation)) continue;
        if (!canAssignUnitToTradeRoute(gameData, u)) continue;
        if (u.getTradeRouteIndex() == static_cast<uint8_t>(routeIdx)) {
            int curStop = u.getTradeRouteStopIndex();
            if (curStop >= stopIdx) {
                curStop = std::max(0, curStop - 1);
                u.setTradeRouteStopIndex(static_cast<uint8_t>(curStop));
            }
        }
    }

    for (int i = stopIdx; i < static_cast<int>(route->entries) - 1; ++i) {
        route->entry[i] = route->entry[i + 1];
    }
    std::memset(&route->entry[route->entries - 1], 0, sizeof(Colonize::TradeRouteEntry));
    route->entries--;
    return true;
}

bool TradeRouteSystem::addStopCargo(
    GameState& state,
    int routeIdx,
    int stopIdx,
    bool isLoad,
    uint8_t cargoType
) {
    auto* route = state.getTradeRoute(routeIdx);
    if (!route || stopIdx < 0 || stopIdx >= static_cast<int>(route->entries) || cargoType >= 16) {
        return false;
    }
    auto& entry = route->entry[stopIdx];
    if (isLoad) {
        if (entry.loadingSize >= 6) return false;
        entry.setLoadCargo(entry.loadingSize, cargoType);
        entry.loadingSize = entry.loadingSize + 1;
    } else {
        if (entry.unloadingSize >= 6) return false;
        entry.setUnloadCargo(entry.unloadingSize, cargoType);
        entry.unloadingSize = entry.unloadingSize + 1;
    }
    return true;
}

bool TradeRouteSystem::removeStopCargo(
    GameState& state,
    int routeIdx,
    int stopIdx,
    bool isLoad,
    int cargoSlot
) {
    auto* route = state.getTradeRoute(routeIdx);
    if (!route || stopIdx < 0 || stopIdx >= static_cast<int>(route->entries)) {
        return false;
    }
    auto& entry = route->entry[stopIdx];
    if (isLoad) {
        if (cargoSlot < 0 || cargoSlot >= static_cast<int>(entry.loadingSize)) return false;
        for (int i = cargoSlot; i < static_cast<int>(entry.loadingSize) - 1; ++i) {
            entry.setLoadCargo(i, entry.getLoadCargo(i + 1));
        }
        entry.setLoadCargo(entry.loadingSize - 1, 0);
        entry.loadingSize = entry.loadingSize - 1;
    } else {
        if (cargoSlot < 0 || cargoSlot >= static_cast<int>(entry.unloadingSize)) return false;
        for (int i = cargoSlot; i < static_cast<int>(entry.unloadingSize) - 1; ++i) {
            entry.setUnloadCargo(i, entry.getUnloadCargo(i + 1));
        }
        entry.setUnloadCargo(entry.unloadingSize - 1, 0);
        entry.unloadingSize = entry.unloadingSize - 1;
    }
    return true;
}

void TradeRouteSystem::onColonyRemoved(
    GameState& state,
    int removedColonyIdx
) {
    const Colonize::GameData* gd = state.getGameData();
    Colonize::GameData emptyGd;
    const Colonize::GameData& refGd = gd ? *gd : emptyGd;

    const int routeCount = static_cast<int>(state.getTradeRouteCount());
    for (int rIdx = 0; rIdx < routeCount; ++rIdx) {
        auto* route = state.getTradeRoute(rIdx);
        if (!route) continue;
        for (int s = static_cast<int>(route->entries) - 1; s >= 0; --s) {
            const uint16_t dest = route->entry[s].destination;
            if (dest == Colonize::TRADE_ROUTE_DEST_EUROPE) continue;
            if (static_cast<int>(dest) == removedColonyIdx) {
                if (route->entries > 1) {
                    deleteStop(state, refGd, rIdx, s);
                } else {
                    // Single remaining stop was removed; invalidate route count=0 entries
                    route->entries = 0;
                    std::memset(&route->entry[0], 0, sizeof(Colonize::TradeRouteEntry));
                }
            } else if (static_cast<int>(dest) > removedColonyIdx) {
                route->entry[s].destination = static_cast<uint16_t>(dest - 1);
            }
        }
    }
}

bool TradeRouteSystem::assignUnitToTradeRoute(
    GameState& state,
    int unitIndex,
    int routeIdx,
    int initialStopIdx
) {
    auto* unit = state.getUnit(unitIndex);
    const auto* route = state.getTradeRoute(routeIdx);
    if (!unit || !route || route->entries == 0) {
        return false;
    }
    if (initialStopIdx < 0 || initialStopIdx >= static_cast<int>(route->entries)) {
        initialStopIdx = 0;
    }
    unit->setTradeRouteIndex(static_cast<uint8_t>(routeIdx));
    unit->setTradeRouteStopIndex(static_cast<uint8_t>(initialStopIdx));
    unit->order = UnitActionSystem::kOrderTradeRoute;
    return true;
}

bool TradeRouteSystem::hasOnlySingleDistinctPort(const Colonize::TradeRouteData& route) {
    if (route.entries <= 1) return true;
    const uint16_t first = route.entry[0].destination;
    for (uint8_t i = 1; i < route.entries; ++i) {
        if (route.entry[i].destination != first) {
            return false;
        }
    }
    return true;
}

int TradeRouteSystem::getEuroBidPrice(
    const GameState& state,
    Colonize::Nation nation,
    Colonize::CargoType cargo
) {
    const int price = static_cast<int>(state.getEuroPrice(nation, cargo));
    return std::max(0, price - 1);
}

void TradeRouteSystem::applyMarketVolumeDrift(
    GameState& state,
    const Colonize::GameData& gameData,
    Colonize::Nation nation,
    Colonize::CargoType cargo,
    int deltaTonsExported
) {
    const int idx = static_cast<int>(cargo);
    if (idx <= 0 || idx >= Colonize::NUM_CARGO_TYPES) return;

    int32_t tons = state.getTradeTons(nation, cargo) + deltaTonsExported;
    state.setTradeTons(nation, cargo, tons);

    // Update TailData::commodityTradeAccumulators[idx - 1]
    auto& accum = state.getTail().commodityTradeAccumulators[idx - 1];
    const int newAccum = std::clamp(static_cast<int>(accum) + deltaTonsExported, 0, 65535);
    accum = static_cast<uint16_t>(newAccum);

    int minPrice = 1;
    int maxPrice = 20;
    if (const auto* info = gameData.getCargoByIndex(idx)) {
        if (info->priceLow > 0) minPrice = info->priceLow;
        if (info->priceHigh > 0) maxPrice = info->priceHigh;
    }

    const int threshold = (nation == Colonize::Nation::Dutch) ? 400 : 200;
    uint8_t curPrice = state.getEuroPrice(nation, cargo);

    if (tons >= threshold) {
        if (curPrice > minPrice) {
            state.setEuroPrice(nation, cargo, static_cast<uint8_t>(curPrice - 1));
            state.setTradeTons(nation, cargo, 0);
        }
    } else if (-tons >= threshold) {
        if (curPrice < maxPrice) {
            state.setEuroPrice(nation, cargo, static_cast<uint8_t>(curPrice + 1));
            state.setTradeTons(nation, cargo, 0);
        }
    }
}

int TradeRouteSystem::sellCargoHoldInEurope(
    GameState& state,
    const Colonize::GameData& gameData,
    int unitIndex,
    int holdSlot,
    bool ignoreBoycott
) {
    auto* unit = state.getUnit(unitIndex);
    if (!unit || unit->type == 0xFF || holdSlot < 0 || holdSlot >= 6) return -1;
    const uint8_t qty = unit->cargoHold[holdSlot];
    if (qty == 0) return -1;

    const uint8_t cargoIdx = unit->getCargoItem(holdSlot);
    if (cargoIdx == 0 || cargoIdx >= Colonize::NUM_CARGO_TYPES) return -1;
    const auto cargo = static_cast<Colonize::CargoType>(cargoIdx);
    const auto nation = static_cast<Colonize::Nation>(unit->owner);

    if (!ignoreBoycott && !isTradeRouteBoycottExempt(state, unit->owner) &&
        state.isCargoBoycotted(nation, cargo)) {
        return -1;
    }

    const int bid = std::max(1, getEuroBidPrice(state, nation, cargo));
    const int gross = static_cast<int>(qty) * bid;
    const int taxRate = state.isRevolution() ? 0 : state.getTaxRate(nation);
    const int tax = (gross * taxRate) / 100;
    const int net = gross - tax;

    state.setGold(nation, state.getGold(nation) + static_cast<uint32_t>(net));
    state.setTradeGold(nation, cargo, state.getTradeGold(nation, cargo) + gross);
    applyMarketVolumeDrift(state, gameData, nation, cargo, static_cast<int>(qty));

    unit->cargoHold[holdSlot] = 0;
    unit->setCargoItem(holdSlot, 0);
    MovementSystem::recalculateHoldsOccupied(state, gameData, unitIndex);
    return net;
}

int TradeRouteSystem::buyCargoInEurope(
    GameState& state,
    const Colonize::GameData& gameData,
    int unitIndex,
    uint8_t cargoType
) {
    auto* unit = state.getUnit(unitIndex);
    if (!unit || unit->type == 0xFF || cargoType == 0 || cargoType >= Colonize::NUM_CARGO_TYPES) {
        return 0;
    }

    const auto nation = static_cast<Colonize::Nation>(unit->owner);
    const auto cargo = static_cast<Colonize::CargoType>(cargoType);
    if (!isTradeRouteBoycottExempt(state, unit->owner) && state.isCargoBoycotted(nation, cargo)) {
        return 0;
    }

    const int capacity = Colony::getCarrierCargoCapacity(unit->type, &gameData);
    auto contained = MovementSystem::getContainedUnits(state, gameData, unitIndex);
    int passengerHolds = 0;
    for (int pIdx : contained) {
        const auto* pu = state.getUnit(pIdx);
        if (pu && pu->type != 0xFF) {
            passengerHolds += (pu->type == static_cast<uint8_t>(Colonize::UnitType::Treasure)) ? 6 : 1;
        }
    }
    int usedCommodityHolds = 0;
    int emptySlot = -1;
    for (int s = 0; s < std::min(6, capacity); ++s) {
        if (unit->cargoHold[s] > 0) {
            usedCommodityHolds++;
        } else if (emptySlot < 0) {
            emptySlot = s;
        }
    }
    if (emptySlot < 0 || passengerHolds + usedCommodityHolds >= capacity) {
        return 0;
    }

    int burden = 0;
    if (const auto* info = gameData.getCargoByIndex(cargoType)) {
        burden = info->burden;
    }
    const int ask = std::max(1, static_cast<int>(state.getEuroPrice(nation, cargo)) + burden);
    const uint32_t curGold = state.getGold(nation);
    int qty = std::min<int>(100, static_cast<int>(curGold / static_cast<uint32_t>(ask)));
    if (qty <= 0) {
        return 0;
    }

    const uint32_t cost = static_cast<uint32_t>(qty * ask);
    state.setGold(nation, curGold - cost);
    unit->setCargoItem(emptySlot, cargoType);
    unit->cargoHold[emptySlot] = static_cast<uint8_t>(qty);
    MovementSystem::recalculateHoldsOccupied(state, gameData, unitIndex);
    applyMarketVolumeDrift(state, gameData, nation, cargo, -qty);
    return qty;
}

bool TradeRouteSystem::isUnitAtDestination(
    const GameState& state,
    const Colonize::UnitData& unit,
    uint16_t dest
) {
    if (dest == Colonize::TRADE_ROUTE_DEST_EUROPE) {
        return unit.getEuropeTransitState() == Colonize::EuropeTransitState::InPort && !unit.isDamaged();
    }
    if (unit.isInEuropeOrTransit()) {
        return false;
    }
    const auto* col = state.getColony(dest);
    if (!col) return false;
    return unit.x == col->x && unit.y == col->y;
}

TradeRouteExecResult TradeRouteSystem::executeUnitTradeRoute(
    GameState& state,
    const Colonize::GameData& gameData,
    int unitIndex,
    bool forceUpdateTarget
) {
    TradeRouteExecResult res;
    res.unitIndex = unitIndex;

    auto* unit = state.getUnit(unitIndex);
    if (!unit || unit->type == 0xFF || unit->order != UnitActionSystem::kOrderTradeRoute) {
        return res;
    }

    if (!canAssignUnitToTradeRoute(gameData, *unit)) {
        unit->order = UnitActionSystem::kOrderNone;
        return res;
    }

    const int routeIdx = unit->getTradeRouteIndex();
    const auto* route = state.getTradeRoute(routeIdx);
    if (!route || route->entries == 0) {
        unit->order = UnitActionSystem::kOrderNone;
        return res;
    }

    int stopIdx = unit->getTradeRouteStopIndex();
    if (stopIdx >= static_cast<int>(route->entries)) {
        stopIdx = 0;
        unit->setTradeRouteStopIndex(0);
    }

    res.routeName = route->name;
    res.tileX = unit->x;
    res.tileY = unit->y;

    // Still sailing in mid-Atlantic transit: wait for TurnSystem voyage timer
    if (unit->isInEuropeOrTransit()) {
        const auto ts = unit->getEuropeTransitState();
        if (ts == Colonize::EuropeTransitState::BoundForEurope ||
            ts == Colonize::EuropeTransitState::ExpectedSoonInEurope ||
            ts == Colonize::EuropeTransitState::BoundForAmerica ||
            ts == Colonize::EuropeTransitState::ExpectedSoonInAmerica) {
            return res;
        }
    }

    auto processCurrentStop = [&](int activeStop) -> bool {
        const auto& entry = route->entry[activeStop];
        const uint16_t dest = entry.destination;
        const bool isEurope = (dest == Colonize::TRADE_ROUTE_DEST_EUROPE);
        Colonize::ColonyData* col = isEurope ? nullptr : state.getColony(dest);
        if (!isEurope && (!col || col->nation != unit->owner)) {
            unit->order = UnitActionSystem::kOrderNone;
            return false;
        }

        // Step 1: Unload requested cargoes
        for (int uSlot = 0; uSlot < static_cast<int>(entry.unloadingSize); ++uSlot) {
            const uint8_t cargo = entry.getUnloadCargo(uSlot);
            for (int h = 0; h < 6; ++h) {
                if (unit->cargoHold[h] > 0 && unit->getCargoItem(h) == cargo) {
                    if (isEurope) {
                        if (sellCargoHoldInEurope(state, gameData, unitIndex, h) < 0) {
                            break; // Boycotted cargo stays aboard
                        }
                    } else {
                        // Automated trade route unloads directly into colony without prompting
                        Colony::unloadCargoFromCarrier(*col, state, unitIndex, h, &gameData);
                    }
                }
            }
        }

        // Step 2: Load requested cargoes
        if (isEurope) {
            for (int lSlot = 0; lSlot < static_cast<int>(entry.loadingSize); ++lSlot) {
                buyCargoInEurope(state, gameData, unitIndex, entry.getLoadCargo(lSlot));
            }
        } else {
            const int capacity = Colony::getCarrierCargoCapacity(unit->type, &gameData);
            const auto nation = static_cast<Colonize::Nation>(unit->owner);
            while (true) {
                int bestCargo = -1;
                int bestScore = 0;
                for (int lSlot = 0; lSlot < static_cast<int>(entry.loadingSize); ++lSlot) {
                    const uint8_t cargo = entry.getLoadCargo(lSlot);
                    if (cargo >= 16) continue;
                    const int stockQty = col->stock[cargo];
                    if (stockQty <= 0) continue;
                    if (!canUnitLoadCargoIntoHold(*unit, capacity, cargo)) continue;
                    const int price = (cargo == 0) ? 1 : static_cast<int>(state.getEuroPrice(nation, static_cast<Colonize::CargoType>(cargo)));
                    const int score = std::min(100, stockQty) * std::max(1, price);
                    if (score > bestScore) {
                        bestScore = score;
                        bestCargo = cargo;
                    }
                }
                if (bestCargo < 0) break;

                if (!Colony::transferCargoToCarrier(*col, state, bestCargo, unitIndex, -1, &gameData)) {
                    break;
                }
            }
        }

        // Step 3: Advance stop cyclically and check single-port @ROUTELOOP
        const int nextStop = (activeStop + 1) % static_cast<int>(route->entries);
        unit->setTradeRouteStopIndex(static_cast<uint8_t>(nextStop));

        if (hasOnlySingleDistinctPort(*route)) {
            unit->order = UnitActionSystem::kOrderNone;
            res.routeLoopTriggered = true;
            return false;
        }
        return true;
    };

    const uint16_t initialDest = route->entry[stopIdx].destination;
    if (isUnitAtDestination(state, *unit, initialDest)) {
        if (!processCurrentStop(stopIdx)) {
            return res;
        }
        stopIdx = unit->getTradeRouteStopIndex();
    }

    // Move toward current stopIdx destination
    const uint16_t targetDest = route->entry[stopIdx].destination;
    if (targetDest == Colonize::TRADE_ROUTE_DEST_EUROPE) {
        if (state.isRevolution()) {
            unit->order = UnitActionSystem::kOrderNone;
            res.revolutionBlockedEurope = true;
            return res;
        }
        if (unit->isInEuropeOrTransit()) {
            return res;
        }
        if (MovementSystem::isSeaLane(state, unit->x, unit->y)) {
            MovementSystem::sendShipToEurope(state, gameData, unitIndex, /*preserveTradeRoute=*/true);
            return res;
        }
        const SDL_Point seaLane = findNearestReachableSeaLane(state, gameData, *unit, unit->x, unit->y);
        if (seaLane.x < 0) {
            unit->order = UnitActionSystem::kOrderNone;
            return res;
        }
        unit->setGotoTarget(static_cast<uint8_t>(seaLane.x), static_cast<uint8_t>(seaLane.y));
        auto path = MovementSystem::findPath(state, gameData, *unit, seaLane.x, seaLane.y);
        if (path.empty()) {
            unit->order = UnitActionSystem::kOrderNone;
            return res;
        }
        size_t stepIdx = 0;
        while (stepIdx < path.size() && MovementSystem::hasMovesRemaining(gameData, *unit)) {
            const auto step = path[stepIdx];
            auto mres = MovementSystem::executeMove(state, gameData, unitIndex, step.x, step.y);
            unit = state.getUnit(unitIndex);
            if (!unit || unit->type == 0xFF) return res;
            if (mres.status != MoveResultStatus::Success &&
                mres.status != MoveResultStatus::LostCityDiscovered) {
                unit->order = UnitActionSystem::kOrderNone;
                return res;
            }
            res.tileX = unit->x;
            res.tileY = unit->y;
            if (MovementSystem::isSeaLane(state, unit->x, unit->y)) {
                MovementSystem::sendShipToEurope(state, gameData, unitIndex, /*preserveTradeRoute=*/true);
                return res;
            }
            stepIdx++;
        }
        unit = state.getUnit(unitIndex);
        if (unit && unit->order == UnitActionSystem::kOrderTradeRoute && !unit->isInEuropeOrTransit()) {
            unit->moves = static_cast<uint8_t>(MovementSystem::getMaxSubPoints(gameData, unit->type));
        }
        return res;
    }

    // Target is a Colony
    const auto* destCol = state.getColony(targetDest);
    if (!destCol || destCol->nation != unit->owner) {
        unit->order = UnitActionSystem::kOrderNone;
        return res;
    }

    if (unit->isInEuropeOrTransit() && unit->getEuropeTransitState() == Colonize::EuropeTransitState::InPort) {
        SDL_Point entryTile = findNearestReachableSeaLane(state, gameData, *unit, destCol->x, destCol->y);
        if (entryTile.x < 0) {
            entryTile = {Colonize::MAP_WIDTH - 2, destCol->y};
        }
        unit->setGotoTarget(static_cast<uint8_t>(entryTile.x), static_cast<uint8_t>(entryTile.y));
        MovementSystem::sendShipToAmerica(state, gameData, unitIndex, entryTile.x, entryTile.y);
        return res;
    }

    if (forceUpdateTarget || state.getColonyAt(unit->x, unit->y) != nullptr ||
        unit->getGotoX() != destCol->x || unit->getGotoY() != destCol->y) {
        unit->setGotoTarget(destCol->x, destCol->y);
    }

    auto path = MovementSystem::findPath(state, gameData, *unit, destCol->x, destCol->y);
    if (path.empty()) {
        unit->order = UnitActionSystem::kOrderNone;
        return res;
    }

    size_t stepIdx = 0;
    while (stepIdx < path.size() && MovementSystem::hasMovesRemaining(gameData, *unit)) {
        const auto step = path[stepIdx];
        auto mres = MovementSystem::executeMove(state, gameData, unitIndex, step.x, step.y);
        unit = state.getUnit(unitIndex);
        if (!unit || unit->type == 0xFF) return res;
        if (mres.status != MoveResultStatus::Success &&
            mres.status != MoveResultStatus::LostCityDiscovered) {
            unit->order = UnitActionSystem::kOrderNone;
            return res;
        }
        res.tileX = unit->x;
        res.tileY = unit->y;
        if (unit->x == destCol->x && unit->y == destCol->y) {
            processCurrentStop(stopIdx);
            break;
        }
        stepIdx++;
    }

    unit = state.getUnit(unitIndex);
    if (unit && unit->order == UnitActionSystem::kOrderTradeRoute && !unit->isInEuropeOrTransit()) {
        unit->moves = static_cast<uint8_t>(MovementSystem::getMaxSubPoints(gameData, unit->type));
    }
    return res;
}

std::vector<TradeRouteExecResult> TradeRouteSystem::advanceTradeRouteUnits(
    GameState& state,
    const Colonize::GameData& gameData
) {
    std::vector<TradeRouteExecResult> results;
    const size_t unitCount = state.getUnits().size();
    for (size_t i = 0; i < unitCount; ++i) {
        const auto& u = state.getUnits()[i];
        if (u.type != 0xFF && u.order == UnitActionSystem::kOrderTradeRoute) {
            auto r = executeUnitTradeRoute(state, gameData, static_cast<int>(i), false);
            if (r.routeLoopTriggered || r.revolutionBlockedEurope) {
                results.push_back(r);
            }
        }
    }
    return results;
}

int TradeRouteSystem::autoLoadBestCargoAtColony(
    GameState& state,
    const Colonize::GameData& gameData,
    int unitIndex,
    int colonyIndex
) {
    auto* unit = state.getUnit(unitIndex);
    auto* col = state.getColony(colonyIndex);
    if (!unit || !col || unit->type == 0xFF || col->nation != unit->owner) {
        return -1;
    }

    const auto nation = static_cast<Colonize::Nation>(unit->owner);
    const int capacity = Colony::getCarrierCargoCapacity(unit->type, &gameData);
    int bestCargo = -1;
    int bestScore = 0;
    for (int c = 0; c < Colonize::NUM_CARGO_TYPES; ++c) {
        if (col->stock[c] <= 0) continue;
        if (!canUnitLoadCargoIntoHold(*unit, capacity, static_cast<uint8_t>(c))) continue;
        int weight = (c == 0) ? 16 : static_cast<int>(state.getEuroPrice(nation, static_cast<Colonize::CargoType>(c))) * 16;
        if (c == static_cast<int>(Colonize::CargoType::Muskets) ||
            c == static_cast<int>(Colonize::CargoType::Tools)) {
            weight = 1; // Defense / construction reserve: load last
        } else if (c == static_cast<int>(Colonize::CargoType::Horses)) {
            weight = (col->stock[c] >= 102) ? weight : 0; // Keep breeding reserve unless surplus
        }
        const int score = std::min<int>(100, col->stock[c]) * weight;
        if (score > bestScore) {
            bestScore = score;
            bestCargo = c;
        }
    }
    if (bestCargo < 0) return -1;

    if (!Colony::transferCargoToCarrier(*col, state, bestCargo, unitIndex, -1, &gameData)) {
        return -1;
    }
    return bestCargo;
}

int TradeRouteSystem::findBestHoldToUnloadAtColony(
    const GameState& state,
    const Colonize::GameData& gameData,
    int unitIndex
) {
    const auto* unit = state.getUnit(unitIndex);
    if (!unit || unit->type == 0xFF) return -1;

    const auto nation = static_cast<Colonize::Nation>(unit->owner);
    int bestSlot = -1;
    int bestScore = -1;
    for (int s = 0; s < 6; ++s) {
        if (unit->cargoHold[s] == 0) continue;
        const uint8_t c = unit->getCargoItem(s);
        int weight = (c == 0) ? 16 : static_cast<int>(state.getEuroPrice(nation, static_cast<Colonize::CargoType>(c))) * 16;
        if (c == static_cast<int>(Colonize::CargoType::Muskets) ||
            c == static_cast<int>(Colonize::CargoType::Tools)) {
            weight = 0; // Highest priority to unload into colony defense/tools
        } else if (c == static_cast<int>(Colonize::CargoType::Horses)) {
            weight = 1;
        }
        const int score = static_cast<int>(unit->cargoHold[s]) * (10000 - std::min(9999, weight));
        if (score > bestScore) {
            bestScore = score;
            bestSlot = s;
        }
    }
    return bestSlot;
}

bool TradeRouteSystem::dumpCargoHoldOverboard(
    GameState& state,
    const Colonize::GameData& gameData,
    int unitIndex,
    int holdSlot
) {
    auto* unit = state.getUnit(unitIndex);
    if (!unit || unit->type == 0xFF || holdSlot < 0 || holdSlot >= 6) {
        return false;
    }
    if (unit->cargoHold[holdSlot] == 0) {
        return false;
    }
    unit->cargoHold[holdSlot] = 0;
    unit->setCargoItem(holdSlot, 0);
    MovementSystem::recalculateHoldsOccupied(state, gameData, unitIndex);
    return true;
}

} // namespace Viceroy
