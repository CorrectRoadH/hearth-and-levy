"""Local MCP controls for an opt-in Hearth & Levy window. LAN play uses the separate game transport."""
import argparse
import ipaddress
import re
from pathlib import Path
from typing import Literal, Any

from mcp.server.fastmcp import FastMCP, Image
from pydantic import BaseModel

from link import Game

server = FastMCP("hearth-and-levy", instructions=(
    "Use game_state and visible_objects to read the local player's view. Order responses confirm submission, "
    "not completion. Check the next game tick and message for the host's decision. Coordinates are world x,z "
    "in metres or viewport pixels measured from top left. All actions stay inside the game."))
game = Game()
PAGES = "none town residents contracts market projects accounts inventory clothing help menu skills fields watch households trader war leader orders armoury relations justice docks".split()
SHEETS = "none settings towns result guide".split()
OBJECTS = {key: n for n, key in enumerate(
    "worker guard spear bowman champion trader ram town house farm mine barracks range market smithy tower workshop wall tree berries rock ore post crag pasture weaver tannery tailor hall manor palisade gate camp armoury wharf".split())}
BUILDINGS = {key: OBJECTS[key] for key in
             "house farm mine barracks range market smithy tower wall pasture weaver tannery tailor hall manor palisade gate armoury wharf".split()}
VERBS = (
    "go advance patrol hold stop target build train research cancel rally buy sell drop evacuate demolish "
    "surrender give formation project pledge assign release reserve charter time_off trade_policy plan "
    "cancel_plan offer withdraw take_offer commission clear_commission crop_plan allocate swap_garment household "
    "watch wall_line trade_office possess direct relinquish war errand leadership counter "
    "field_order justice relations fishery ordnance hero").split()
TOWN_VERBS = {name: n for n, name in enumerate(VERBS)
              if name not in {"build", "train", "drop", "evacuate", "demolish", "give", "direct"}}
CRAFTS = "town_charter crop_rotation frame_saw masonry tempered_steel reinforced_mail fletching merchant_guild".split()
JOBS = "auto build food timber stone ore smith watch trade archer shepherd weave tan tailor sow cook fish explore".split()
ARMS = "sword war_spear bow shield hide_coat gambeson mail plate".split()
GOODS = ("food wood stone gold ore sword wool cloth hide leather dye wheat barley peas "
         "war_spear bow shield hide_coat gambeson mail plate fish club pebble hat shirt legwear boots").split()
FIELD = "move advance attack hold patrol halt muster arm recall release".split()
ROLES = "none levy sword spear archer scout fists club stones".split()
JUSTICE = "pardon restitution exile".split()
TRAVEL = "stay visit settle".split()
FISHERY = "launch fish return resume".split()
ORDNANCE = "borrow return purchase commission household equip stow".split()
RECALL = {f"alt+{n}": n for n in range(1, 5)}
KEYS = {"space": 32, "esc": 27, "tab": 9, "home": 36, "shift": 16, "ctrl": 17, "enter": 13,
        "plus": 187, "minus": 189, "left": 37, "up": 38, "right": 39, "down": 40,
        **{str(n): ord(str(n)) for n in range(10)}, **{chr(n).lower(): n for n in range(65, 91)},
        **{f"f{n}": 111 + n for n in range(1, 5)}}


@server.tool()
def game_start(map_name: Literal["plains", "ridge", "crossroads", "frontier", "muster", "estuary"] = "plains",
               seed: int = 913, rivals: int | None = None, paused: bool = False,
               faction: Literal["medieval", "rome", "greek"] = "medieval",
               first_rival: Literal["medieval", "rome", "greek", "barbarian"] | None = None,
               level: Literal["easy", "normal", "hard"] = "normal",
               speed: float = 4, hero: bool = False, hidden: bool = False) -> dict[str, Any]:
    """Start a solo playtest. MCP tests default to 4x. Ordinary play starts at 1x. Set hidden for a game without a window."""
    if rivals is None:
        rivals = 3 if map_name in ("estuary", "muster") else 1
    if seed not in range(2**32) or rivals not in (1, 2, 3) or speed not in (.5, 1, 2, 4):
        raise ValueError("Set a 32-bit seed, 1 to 3 rivals and speed 0.5, 1, 2 or 4")
    args = ["--map", map_name, "--seed", str(seed), "--rivals", str(rivals), "--level", level, "--faction", faction]
    if hero:
        args.append("--hero")
    if hidden:
        args.append("--hidden")
    if first_rival:
        args.extend(["--rival", first_rival])
    game.start([*args, "--paused"])
    return game.command("clock", int(paused), speed)


@server.tool()
def game_lan(mode: Literal["host", "join"], address: str = "", port: int = 27770, name: str = "Player",
             faction: Literal["medieval", "rome", "greek"] = "medieval",
             map_name: Literal["plains", "ridge", "crossroads", "frontier", "muster", "estuary"] = "plains",
             seed: int = 913, speed: float = 4, loopback: bool = False, hero: bool = False,
             hidden: bool = False) -> dict[str, Any]:
    """Open a LAN lobby. Host listens on the chosen game port. Join takes the host IPv4.
    Run a separate MCP server per player. Hosts default to 4x for testing. Use loopback for one-PC tests.
    Use controls and pointer for ready/start and game_clock on the host."""
    if not 1 <= port <= 65535 or seed not in range(2**32) or not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9 _-]{0,17}", name):
        raise ValueError("Set a valid game port, unsigned 32-bit seed and a player name of 1 to 18 characters")
    args = ["--name", name, "--faction", faction]
    if hidden:
        args.append("--hidden")
    if hero:
        args.append("--hero")
    if mode == "host":
        if speed not in (.5, 1, 2, 4):
            raise ValueError("Use speed 0.5, 1, 2 or 4")
        args.extend(["--host", "--port", str(port), "--map", map_name, "--seed", str(seed), "--speed", f"{speed:g}"])
        if loopback:
            args.append("--loopback")
    else:
        if loopback:
            raise ValueError("Use loopback on the host and join 127.0.0.1")
        host = ipaddress.IPv4Address(address)
        if host.is_unspecified or host.is_multicast or host.is_reserved:
            raise ValueError("Use the host's IPv4 address")
        args.extend(["--join", f"{host}:{port}"])
    return game.start(args)


@server.tool()
def game_stop() -> dict[str, Any]:
    """Close the game that this server launched. Games started for this link keep no saved towns."""
    return game.stop()


@server.tool()
def game_state() -> dict[str, Any]:
    """Read match, clock, camera, selection, local household count, resources and recent host feedback."""
    return game.command("state")


@server.tool()
def view_game() -> Image:
    """See the current native game frame, including its HUD. Never reads other windows."""
    return Image(data=game.frame(), format="png")


@server.tool()
def visible_objects(group: Literal["all", "own", "buildings", "resources", "residents", "rivals"] = "own",
                    offset: int = 0, limit: int = 30, object_id: int = 0) -> dict[str, Any]:
    """Inspect visible units and sites, or one ID. Pages hold up to 200 results. No unseen enemy data."""
    return game.command("objects", group, offset, limit, object_id)


@server.tool()
def town_council() -> dict[str, Any]:
    """Read the player's leader, errand, watch, trader, war council, plans, research and current order serials."""
    return game.command("council")


@server.tool()
def market_book() -> dict[str, Any]:
    """Read local public stores, posted prices, demand, reserves and available trade offers."""
    return game.command("market")


@server.tool()
def household(resident: int) -> dict[str, Any]:
    """Read the resident's personal items and their family's home chest, purse, food and policies."""
    return game.command("family", resident)


@server.tool()
def interaction() -> dict[str, Any]:
    """Read the first-person work target, reach, held counter page, available keys, aim and stamina."""
    return game.command("interaction")


@server.tool()
def game_clock(paused: bool | None = None, speed: float = 0) -> dict[str, Any]:
    """Host control. Speed 0 keeps the rate. Slowing a multiplayer match to 1x starts a vote."""
    return game.command("clock", -1 if paused is None else int(paused), speed)


@server.tool()
def clock_vote(action: Literal["request", "approve", "decline"]) -> dict[str, Any]:
    """Request normal speed or answer the shared vote. Inspect game_state.clock_vote after delivery."""
    return game.command("vote", {"request": -1, "approve": 1, "decline": 0}[action])


@server.tool()
def camera(x: float = 0, z: float = 0, object_id: int = 0, zoom: float = 0,
           heading: int = -1, follow: bool = False) -> dict[str, Any]:
    """Centre on an object or x,z. Zoom is view height 2.4..90 m, 0 unchanged. Heading 0..7 or -1 unchanged."""
    return game.command("camera", object_id, x, z, zoom, heading, int(follow))


@server.tool()
def select(object_id: int, extend: bool = False) -> dict[str, Any]:
    """Select a visible site or resident. Use zero to clear. Extend toggles membership of a selection."""
    return game.command("select", object_id, int(extend))


@server.tool()
def panel(name: str) -> dict[str, Any]:
    """Show a named page, one of the sheets settings, towns, result and guide, or 'none' for the map.
    See catalogue for all page names. The sheets also open in the lobby."""
    name = name.lower()
    if name in SHEETS[1:]:
        return game.command("overlay", SHEETS.index(name))
    return game.command("panel", PAGES.index(name))


@server.tool()
def say(text: str, allies: bool = False) -> dict[str, Any]:
    """Write a line to every player of a multiplayer match, or only to human allies. game_state.chat shows recent lines."""
    if not text.isascii() or not text.isprintable() or text != text.strip() or not 1 <= len(text) <= 100:
        raise ValueError("Write one line of 1 to 100 printable characters")
    return game.command("say", int(allies), text)


@server.tool()
def controls() -> dict[str, Any]:
    """List clickable areas on the current game HUD, with hints and viewport positions."""
    return game.command("buttons")


@server.tool()
def pointer(action: Literal["hover", "click", "right", "extend", "drag", "scroll", "left_down", "left_up", "right_down", "right_up"], x: float, y: float,
            end_x: float | None = None, end_y: float | None = None, scroll: int = 0) -> dict[str, Any]:
    """Move or click inside the game. Drag to end_x,end_y. Scroll ranges from -8 to +8. Uses viewport pixels."""
    return game.command("pointer", action, x, y, x if end_x is None else end_x, y if end_y is None else end_y, scroll)


@server.tool()
def key(name: str, action: Literal["tap", "down", "up"] = "tap") -> dict[str, Any]:
    """Game input only. Use down then up for movement, Shift or Ctrl. Tap Alt+1 to Alt+4 to recall groups."""
    name = name.lower()
    if name in RECALL:
        if action != "tap":
            raise ValueError("Use tap to recall a group")
        return game.command("recall", RECALL[name])
    if name not in KEYS:
        raise ValueError("Choose a key from catalogue")
    return game.command("key", KEYS[name], ["tap", "down", "up"].index(action))


@server.tool()
def lobby_text(text: str) -> dict[str, Any]:
    """Replace the name or IPv4 address field clicked in the local lobby. No desktop input or clipboard."""
    if not text.isascii() or not text.isprintable() or text != text.strip() or not 1 <= len(text) <= 33:
        raise ValueError("Use 1 to 33 printable ASCII characters with no leading or trailing spaces")
    return game.command("lobby_text", text)


@server.tool()
def look(yaw_degrees: float, pitch_degrees: float = 0) -> dict[str, Any]:
    """Aim in first person in degrees. Use possess or V to enter, relinquish or V to return."""
    return game.command("look", yaw_degrees, pitch_degrees)


@server.tool()
def catalogue() -> dict[str, Any]:
    """Discover names and numeric IDs for orders, projects and panels. Lists are indexed from zero."""
    return dict(pages=PAGES, buildings=BUILDINGS, objects=OBJECTS, verbs=TOWN_VERBS, jobs=JOBS, goods=GOODS, keys=[*KEYS, *RECALL],
                field_order=FIELD, roles=ROLES, justice=JUSTICE, relations=["free_trade", "travel"], travel=TRAVEL,
                research=CRAFTS, journeys=["home", "outward", "meeting", "inward"], ordnance=ORDNANCE, arms=ARMS, fishery=FISHERY,
                sailing=["fitting", "moored", "outward", "nets", "inward"],
                war_block="none consent defence_only home_threat troops funds trade no_target".split(),
                war_outcome="none relieved recalled alarm losses empty timeout captured treaty outnumbered".split(),
                seats=["open", "human", "easy", "normal", "hard", "closed"],
                factions=["medieval", "rome", "greek", "barbarian"],
                charters=["reciprocal", "wages", "commons"],
                household=["meals", "fuel", "savings", "trade"], shopping=["open", "buy_only", "closed"],
                allocation="grant provision_home deposit withdraw sell buy stock_pantry change fitting restock neighbour".split(),
                counter="donate import export commission clear_commission rest leave stand_down".split(),
                clothing=dict(tier=["plain", "sturdy", "fine"], pattern=["solid", "stripes", "checks", "embroidery"],
                              dye="flax madder woad sage ochre plum umber".split(), fit=["male", "female"]),
                errand=["accept", "cancel"], errand_kind=["none", "supply", "build", "repair", "escort"],
                errand_stage=["none", "offered", "active", "paid", "ended"], penalties=["warning", "fine", "duty"],
                war_stage="peace shortage petition scout muster march collect return recover".split(),
                watch=["guards", "archers", "protect"], trade_office=["appoint", "domestic", "foreign"],
                trade_policy=["economy", "tax", "defence"], formation=["line", "column", "square", "loose"],
                leadership=["appoint", "goal", "style", "bonus", "tax", "penalty", "pardon"],
                goals=["auto", "food", "housing", "defence", "trade"],
                styles=["persuade", "reward", "compel", "entrust"], war=["consult", "delegate", "defend", "approve", "recall", "settle"])


class Clothing(BaseModel):
    tier: int = 0
    pattern: int = 0
    dye: int = 0
    cut: int = 0
    fit: int = 0


@server.tool()
def order(verb: str, value: int = 0, target: int = 0, ids: list[int] | None = None, x: float = 0, z: float = 0,
          end_x: float = 0, end_z: float = 0, rate: int = 0, serial: int = 0, style: Clothing | None = None) -> dict[str, Any]:
    """Submit a player command. See catalogue for verb and value indices. Subjects go in ids.
    Use go/advance/patrol with x,z. Target/possess take an object ID in target. Assign takes a job value.
    For leadership, watch and war use their action index and target, plus current serial when required.
    Host checks costs, role, timing and visibility. Check state again after a tick for an error message."""
    style = style or Clothing()
    ids = ids or []
    if verb.lower() not in TOWN_VERBS:
        raise ValueError("Choose a town verb from catalogue")
    return game.command("order", TOWN_VERBS[verb.lower()], value, target, x, z, end_x, end_z, rate,
                        serial, style.tier, style.pattern, style.dye, style.cut, style.fit, len(ids), *ids)


@server.tool()
def field_order(action: Literal["move", "advance", "attack", "hold", "patrol", "halt", "muster", "arm", "recall", "release"],
                ids: list[int] | None = None, everyone: bool = False,
                role: Literal["levy", "sword", "spear", "archer", "scout", "fists", "club", "stones"] | None = None,
                target: int = 0, x: float | None = None, z: float | None = None) -> dict[str, Any]:
    """Override the selected adults or the given IDs. Interrupted work may cost household trust.
    Set everyone to command the town. Arm filters the town to eligible recruits for the requested role.
    Fists are immediate. Club uses one wood and stones split one stone into six throws.
    Wait until equipping clears or issue an immediate attack to interrupt assembly.
    Move, advance and patrol take coordinates. Attack takes a visible enemy ID. Release returns loans."""
    if (action == "arm") != (role is not None) or (action == "attack") != (target > 0) or target < 0:
        raise ValueError("Use role only for arm and a positive target only for attack")
    located = action in ("move", "advance", "patrol")
    if located != (x is not None) or located != (z is not None):
        raise ValueError("Use both x and z only for move, advance or patrol")
    if everyone:
        if ids is not None:
            raise ValueError("Choose either everyone or explicit IDs")
        residents = visible_objects("residents", limit=200)["items"]
        ids = [p["id"] for p in residents if p["commandable"]
               and (role not in ("sword", "spear", "archer") or p["can_train"])]
    elif ids is None:
        ids = game_state()["selected"]
    if not ids or len(ids) != len(set(ids)):
        raise ValueError("Select eligible residents with distinct IDs")
    return order("field_order", FIELD.index(action), ROLES.index(role) if role else target,
                 ids, x if located else 0, z if located else 0)


@server.tool()
def equipment(action: Literal["borrow", "return", "purchase", "commission", "household", "equip", "stow"],
              item: str, resident: int = 0, amount: int = 0) -> dict[str, Any]:
    """Order one article from catalogue arms. Purchase uses the resident's purse and household uses family money.
    Set amount to the current market_book price for either purchase. Commission sets a public stock goal of
    zero to 32 with no resident. Loans and purchases require travel. Equip and stow use private possessions."""
    if item not in ARMS or resident < 0 or (action == "commission") != (resident == 0):
        raise ValueError("Choose an arms item and a resident except when commissioning stock")
    if action == "commission":
        if not 0 <= amount <= 32:
            raise ValueError("Set a stock goal of 0 to 32")
    elif action in ("purchase", "household"):
        if amount < 1:
            raise ValueError("Supply the price from market_book")
    elif amount:
        raise ValueError("Set amount only for purchases and commissions")
    return order("ordnance", ORDNANCE.index(action), GOODS.index(item), [resident] if resident else [], rate=amount)


@server.tool()
def battering_ram(ids: list[int] | None = None, armoury: int = 0) -> dict[str, Any]:
    """Build a ram with three trained soldiers from the selection or supplied IDs.
    The host chooses an idle armoury unless given its ID. Order one crew member to move the ram."""
    group = ids if ids is not None else game_state()["selected"]
    if len(group) < 3 or len(group) != len(set(group)):
        raise ValueError("Select at least three distinct soldiers")
    return game.command("order", VERBS.index("train"), OBJECTS["ram"], armoury,
                        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, len(group), *group)


@server.tool()
def research(subject: str, give_up: bool = False) -> dict[str, Any]:
    """Begin one of catalogue research, or give it up for what has not been used up yet. The town pays the price
    from its stores and needs the workshop named in town_council.research. Five subjects need the charter first."""
    if subject not in CRAFTS:
        raise ValueError("Choose a subject from catalogue research")
    return order("research", CRAFTS.index(subject), int(give_up))


@server.tool()
def rally(x: float | None = None, z: float | None = None) -> dict[str, Any]:
    """Raise a flag where newly armed people and a raised militia gather. Without coordinates, take it down."""
    if (x is None) != (z is None):
        raise ValueError("Supply both coordinates or neither")
    return order("rally", int(x is not None), x=x or 0, z=z or 0)


@server.tool()
def diplomacy(slot: int, policy: Literal["propose", "withdraw", "stay", "visit", "settle"]) -> dict[str, Any]:
    """Propose or accept reciprocal free trade with a slot, or withdraw. After signing, choose whether
    your residents stay, visit the other market or may move permanently. Read town_council for responses."""
    if slot not in range(4):
        raise ValueError("Supply a town slot from 0 to 3")
    if policy in TRAVEL:
        return order("relations", 1, slot, rate=TRAVEL.index(policy))
    return order("relations", 0, slot, rate=int(policy == "propose"))


@server.tool()
def justice(resident: int, action: Literal["pardon", "restitution", "exile"]) -> dict[str, Any]:
    """Decide a current offence or debt. Exile expels the person permanently and can strengthen a bandit camp."""
    return order("justice", JUSTICE.index(action), ids=[resident])


@server.tool()
def harbour() -> dict[str, Any]:
    """Survey a landing near town, or inspect your wharves, skiff positions, crew, catch and return orders."""
    return game.command("harbour")


@server.tool()
def fishing(wharf: int, action: Literal["launch", "fish", "return", "resume"],
            x: float | None = None, z: float | None = None) -> dict[str, Any]:
    """Launch a skiff for 24 timber, mark reachable surveyed water, recall and hold, or resume automatic fishing.
    Assign a fisher through order with verb assign and the fish job index. Only fish takes x,z."""
    if (action == "fish") != (x is not None) or (action == "fish") != (z is not None):
        raise ValueError("Supply both coordinates for a fishing ground only")
    return order("fishery", FISHERY.index(action), wharf, x=x or 0, z=z or 0)


@server.tool()
def build(kind: str, x: float, z: float, queue: bool = False,
          end_x: float | None = None, end_z: float | None = None) -> dict[str, Any]:
    """Fund a building or queue it. Palisade and wall take both endpoints. Gates snap as in the game."""
    kind = kind.lower()
    if kind not in BUILDINGS:
        raise ValueError("Choose a building from catalogue")
    value = BUILDINGS[kind]
    if kind in ("wall", "palisade"):
        if end_x is None or end_z is None:
            raise ValueError("Set the second endpoint")
        return order("wall_line", int(queue), value, x=x, z=z, end_x=end_x, end_z=end_z)
    return order("plan" if queue else "project", value, x=x, z=z)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pid", type=int, default=0, help="Attach to a local process started with --mcp")
    parser.add_argument("--exe", type=Path, help="Fixed game program to launch via game_start")
    config = parser.parse_args()
    if not (config.pid or config.exe):
        parser.error("Set --pid or --exe")
    game.pid = config.pid
    game.exe = config.exe.resolve(strict=True) if config.exe else None
    try:
        server.run(transport="stdio")
    finally:
        game.abandon()
