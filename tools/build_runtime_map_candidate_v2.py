#!/usr/bin/env python3
"""Compile the provisional County GIS map into PSP runtime data.

The map is enabled by default when generated, with LEGACY_MAP=1 as a rollback.
Horizontal alignment remains explicitly provisional, not survey-verified.
"""
import argparse, csv, heapq, json, math, re
from pathlib import Path
from pyproj import Transformer
from shapely.geometry import shape, box, LineString, MultiLineString, GeometryCollection
from shapely.ops import transform, unary_union

SIZE=512
RADIUS=2500.0
MPT=5000.0/SIZE
SUB=64

def lines_of(g):
    if g.is_empty: return
    if g.geom_type=="LineString": yield g
    elif hasattr(g,"geoms"):
        for q in g.geoms: yield from lines_of(q)

def style_decl(src,name):
    m=re.search(r"(const uint8_t "+re.escape(name)+r"\[256\]\s*=\s*\{.*?\};)",src,re.S)
    if not m: raise ValueError("legacy style table missing: "+name)
    return m.group(1)

def runtime_street_labels(candidate):
    """Return the bounded street-name table and its half-resolution tile grid."""
    source_names = candidate.get("street_names", [""])
    if not source_names:
        source_names = [""]
    names = [str(name)[:48] for name in source_names[:222]]
    names += [""] * (222 - len(names))
    grid = candidate.get("street_grid")
    if grid is None:
        grid = [[0] * (SIZE // 2) for _ in range(SIZE // 2)]
    if len(grid) != SIZE // 2 or any(len(row) != SIZE // 2 for row in grid):
        raise ValueError("street label grid must be 256x256")
    max_id = len(source_names) - 1
    for row in grid:
        if any(int(value) < 0 or int(value) > max_id for value in row):
            raise ValueError("street label grid references an unknown street name")
    return names, grid


def hydro_grids(candidate):
    """Keep polygon waterbodies and line waterways as separate raster layers.

    The runtime ground map has one full-tile water class. Promoting a one-cell
    OSM flowline to that class paints an entire ~9.77 m tile as water and can
    turn narrow streams into a checkerboard of blue terrain. Flowlines remain
    available for a later narrow-channel renderer and are not waterbody cells.
    """
    water = candidate["water_grid"]
    streams = candidate.get("stream_grid", [[0] * SIZE for _ in range(SIZE)])
    for name, grid in (("water_grid", water), ("stream_grid", streams)):
        if len(grid) != SIZE or any(len(row) != SIZE for row in grid):
            raise ValueError(f"{name} must be a 512x512 raster")
    return water, streams


def world_scale_define():
    """Emit the physical tile scale consumed by the runtime world layer."""
    return f"#define MAP_METRES_PER_TILE {MPT:.9f}f"

def grid_rows(grid, fn):
    return "{\n"+",\n".join("{"+",".join(fn(v) for v in row)+"}" for row in grid)+"\n}"

def build_frontage_walk_grid(road, building, water, rail, speedway_track):
    """Pave only the road-facing cell between a building and a nearby road.

    The 9.765625 m candidate raster is too coarse for a full sidewalk apron:
    dilating every footprint by a 3x3 block made concrete yards nearly 20 m
    deep. A frontage cell must touch a building on one side and a road on
    another, leaving yards and non-street-facing sides as their original land.
    """
    walk = [[0] * SIZE for _ in range(SIZE)]
    directions = ((0, -1), (1, 0), (0, 1), (-1, 0))
    for y in range(SIZE):
        for x in range(SIZE):
            if not building[y][x]:
                continue
            for bx, by in directions:
                xx, yy = x + bx, y + by
                if not (0 <= xx < SIZE and 0 <= yy < SIZE):
                    continue
                if (building[yy][xx] or road[yy][xx] or water[yy][xx]
                        or rail[yy][xx] or speedway_track[yy][xx]):
                    continue
                road_facing = any(
                    0 <= xx + rx < SIZE and 0 <= yy + ry < SIZE
                    and road[yy + ry][xx + rx]
                    for rx, ry in directions
                )
                if road_facing:
                    walk[yy][xx] = 1
    return walk

def choose_landmark_camera_tile(lx, ly, building, water, rail, speedway_track, road, frontage_walk):
    """Choose a clear south-side camera tile for a landmark scene preview.

    Coordinates are candidate-grid tile coordinates. The selected camera cell
    is centered on an unobstructed tile, with sidewalk frontage preferred.
    """
    # Speedway is an oval, not a point landmark. The generic south-side
    # camera search would place the camera inside the oval's grassy infield,
    # hiding the track itself. Detect a nearby track ring and move the camera
    # beyond its southern edge, facing north across the racing surface.
    track_cells = []
    for ty in range(max(0, int(math.floor(ly))-40), min(SIZE, int(math.ceil(ly))+41)):
        for tx in range(max(0, int(math.floor(lx))-40), min(SIZE, int(math.ceil(lx))+41)):
            if speedway_track[ty][tx]:
                track_cells.append((tx, ty))
    if track_cells:
        south_edge = max(y for _, y in track_cells)
        outside = []
        for cy in range(south_edge+1, min(SIZE-1, south_edge+9)):
            for cx in range(max(1, int(round(lx))-8), min(SIZE-1, int(round(lx))+9)):
                if building[cy][cx] or water[cy][cx] or rail[cy][cx] or speedway_track[cy][cx] or road[cy][cx]:
                    continue
                sidewalk = bool(frontage_walk[cy][cx])
                score = abs((cx+0.5)-lx) + abs(cy-(south_edge+1))*0.35 + (0 if sidewalk else 0.1)
                outside.append((score, cx, cy, sidewalk))
        if outside:
            _, cx, cy, sidewalk = min(outside)
            return cx+0.5, cy+0.5, sidewalk

    candidates = []
    for cy in range(max(1, int(math.floor(ly))-9), min(SIZE-1, int(math.ceil(ly))+10)):
        for cx in range(max(1, int(math.floor(lx))-7), min(SIZE-1, int(math.ceil(lx))+8)):
            dx = (cx+0.5)-lx
            dy = (cy+0.5)-ly
            if dy < 1.5 or abs(dx) > 6.0 or dy > 7.0:
                continue
            if building[cy][cx] or water[cy][cx] or rail[cy][cx] or speedway_track[cy][cx] or road[cy][cx]:
                continue
            sidewalk = bool(frontage_walk[cy][cx])
            score = abs(math.hypot(dx, dy)-2.6) + (0 if sidewalk else 3.0) + abs(dx)*0.08
            candidates.append((score, cx, cy, sidewalk))
    if not candidates:
        raise ValueError("no unobstructed south-side landmark camera tile")
    _, cx, cy, sidewalk = min(candidates)
    return cx+0.5, cy+0.5, sidewalk

def speedway_site_score(distance_to_road, blocked_cells, terrain_relief_m):
    """Prefer a flat, open oval site while keeping it connected to mapped roads."""
    if terrain_relief_m > 8.0:
        return None
    return distance_to_road + blocked_cells * 100.0 + terrain_relief_m * 2.0

def terrain_height_at_tile(terrain, tx, ty):
    grid = terrain["elevation_m"]
    gh, gw = int(terrain["grid_height"]), int(terrain["grid_width"])
    gx = (tx + 0.5) / SIZE * (gw - 1)
    gy = (ty + 0.5) / SIZE * (gh - 1)
    x0, y0 = int(gx), int(gy)
    x1, y1 = min(gw - 1, x0 + 1), min(gh - 1, y0 + 1)
    fx, fy = gx - x0, gy - y0
    a = float(grid[y0][x0]) * (1.0 - fx) + float(grid[y0][x1]) * fx
    b = float(grid[y1][x0]) * (1.0 - fx) + float(grid[y1][x1]) * fx
    return a * (1.0 - fy) + b * fy

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--roads",required=True)
    ap.add_argument("--candidate",required=True)
    ap.add_argument("--terrain",required=True)
    ap.add_argument("--controls",default="data/lewistown_landmark_controls.csv")
    ap.add_argument("--legacy-source",default="src/map_data.c")
    ap.add_argument("--out-dir",default="build")
    ap.add_argument("--imagery-source",default="Mifflin County GIS orthophoto")
    a=ap.parse_args()
    cand=json.loads(Path(a.candidate).read_text())
    terrain=json.loads(Path(a.terrain).read_text())
    if cand["metadata"]["width"]!=SIZE or cand["metadata"]["height"]!=SIZE: raise ValueError("candidate grid must be 512x512")
    if terrain["grid_width"]!=513 or terrain["grid_height"]!=513 or terrain["missing_vertex_count"]: raise ValueError("terrain grid must be a complete 513x513 tile-resolution surface")
    roads=json.loads(Path(a.roads).read_text())
    to_utm=Transformer.from_crs(3857,32618,always_xy=True)
    anchor=Transformer.from_crs(4326,32618,always_xy=True).transform(-77.57488,40.59761)
    extent=box(anchor[0]-RADIUS,anchor[1]-RADIUS,anchor[0]+RADIUS,anchor[1]+RADIUS)
    projected=[]
    for f in roads.get("features",[]):
        g=f.get("geometry")
        if not g: continue
        q=transform(to_utm.transform,shape(g)).intersection(extent)
        projected.extend(list(lines_of(q)))
    if not projected: raise ValueError("no County road geometry intersects the 5 km map")
    noded=unary_union(projected)
    node_map={}; edge_set=set()
    def node_id(x,y):
        tx=(x-anchor[0]+RADIUS)/MPT; ty=(RADIUS-(y-anchor[1]))/MPT
        p=(max(0,min(32768,round(tx*SUB))),max(0,min(32768,round(ty*SUB))))
        if p not in node_map: node_map[p]=len(node_map)
        return node_map[p]
    for ln in lines_of(noded):
        coords=list(ln.coords)
        if len(coords)<2: continue
        # Preserve every bend in each noded GIS centerline. Connecting only
        # the first and last coordinate creates straight chord shortcuts
        # across curved roads, which can make a reported driving route
        # shorter than the true geometric separation between landmarks.
        previous=node_id(*coords[0])
        for coordinate in coords[1:]:
            current=node_id(*coordinate)
            if previous!=current:
                edge_set.add(tuple(sorted((previous,current))))
            previous=current
    if not edge_set: raise ValueError("County road graph produced no edges")
    adj=[set() for _ in node_map]
    for u,v in edge_set: adj[u].add(v); adj[v].add(u)
    # Keep the largest connected component as the drivable AI graph. All
    # source roads remain in the visual tile raster.
    unseen=set(range(len(adj))); comps=[]
    while unseen:
        root=unseen.pop(); comp={root}; stack=[root]
        while stack:
            u=stack.pop()
            for v in adj[u]&unseen: unseen.remove(v); comp.add(v); stack.append(v)
        comps.append(comp)
    keep=max(comps,key=len)
    old_ids=sorted(keep); remap={old:i for i,old in enumerate(old_ids)}
    nodes=[list(node_map.keys())[i] for i in old_ids]
    links=[]
    for old in old_ids:
        p=node_map.keys()
        x,y=nodes[remap[old]]
        nbr=sorted((remap[v] for v in adj[old] if v in keep),
                   key=lambda v: math.atan2(nodes[v][1]-y,nodes[v][0]-x))
        if len(nbr)>6: raise ValueError(f"road junction degree exceeds six at node {old}: {len(nbr)}")
        links.append(nbr+[-1]*(6-len(nbr)))
    if len(nodes)>30000: raise ValueError("road graph exceeds PSP node-index limit")
    gis_core_nodes=len(nodes)
    road=cand["road_grid"]; building=cand["building_grid"]; rail=cand["rail_grid"]
    water, streams = hydro_grids(cand)
    street_names, street_grid = runtime_street_labels(cand)
    # Mark graph nodes on the raster so map validation can verify road access.
    for sx,sy in nodes:
        x=min(SIZE-1,sx//SUB); y=min(SIZE-1,sy//SUB); road[y][x]=1
    # Find a genuine open-space gameplay extension for Middle Road Speedway.
    # The real venue lies outside this 5 km window, so this oval is deliberately
    # synthetic and is placed only where County building/water/rail masks show
    # enough clear ground and a short, unobstructed connection to a mapped road.
    rx, ry = 18, 11
    road_node_tiles = [(p[0]//SUB,p[1]//SUB,i) for i,p in enumerate(nodes)]
    if not road_node_tiles:
        raise ValueError("cannot place Speedway extension without mapped road-graph nodes")
    # Index graph nodes by tile once. The previous implementation scanned
    # every graph node for every tile in every search ring, multiplying the
    # map-wide placement sweep by the full node count.
    road_nodes_by_tile = {}
    for nx,ny,ni in road_node_tiles:
        road_nodes_by_tile.setdefault((nx,ny), []).append(ni)
    def nearest_road(start, limit=34):
        sx,sy=start
        for radius in range(limit+1):
            for ox in range(-radius,radius+1):
                oy=radius-abs(ox)
                offsets=((ox,oy),) if oy==0 else ((ox,oy),(ox,-oy))
                for dy_pair in offsets:
                    xx,yy=sx+dy_pair[0],sy+dy_pair[1]
                    candidates=road_nodes_by_tile.get((xx,yy))
                    if candidates:
                        return (xx,yy),radius,min(candidates)
        return None,None,None
    best = None
    for cy in range(40, SIZE-40, 8):
        for cx in range(40, SIZE-40, 8):
            blocked = 0
            for yy in range(cy-ry-3, cy+ry+4):
                for xx in range(cx-rx-3, cx+rx+4):
                    if building[yy][xx] or water[yy][xx] or rail[yy][xx]:
                        blocked += 1
            if blocked > 2:
                continue
            # The oval itself must be completely free of building, water,
            # and rail cells; a mostly-clear bounding box is not sufficient.
            track_blocked = False
            track_heights = []
            for yy in range(cy-ry-2, cy+ry+3):
                for xx in range(cx-rx-2, cx+rx+3):
                    q=((xx-cx)/rx)**2+((yy-cy)/ry)**2
                    if 0.82 <= q <= 1.22:
                        if building[yy][xx] or water[yy][xx] or rail[yy][xx]:
                            track_blocked = True
                            break
                        track_heights.append(terrain_height_at_tile(terrain, xx, yy))
                if track_blocked:
                    break
            if track_blocked or not track_heights:
                continue
            terrain_relief = max(track_heights) - min(track_heights)
            start = (cx-rx-1, cy)
            near,dist,near_node = nearest_road(start)
            if near is None:
                continue
            # Bresenham-check the proposed access spur; never cut through a
            # mapped building, waterbody, or railway to force a connection.
            x0,y0=start; x1,y1=near
            dx,dy=abs(x1-x0),abs(y1-y0); sx=1 if x0<x1 else -1; sy=1 if y0<y1 else -1
            err=dx-dy; x,y=x0,y0; clear=True
            while True:
                if building[y][x] or water[y][x] or rail[y][x]:
                    clear=False; break
                if (x,y)==(x1,y1): break
                e2=2*err
                if e2>-dy: err-=dy; x+=sx
                if e2<dx: err+=dx; y+=sy
            if not clear:
                continue
            score=speedway_site_score(dist, blocked, terrain_relief)
            if score is None:
                continue
            if best is None or score < best[0]:
                best=(score,cx,cy,near,near_node,terrain_relief,sum(track_heights)/len(track_heights))
    if best is None:
        raise ValueError("no flat, clear, road-accessible site found for Speedway extension")
    _, spw_x, spw_y, access_target, access_graph_node, speedway_relief_m, speedway_mean_elevation_m = best
    speedway=(float(spw_x),float(spw_y))
    speedway_track=[[0]*SIZE for _ in range(SIZE)]
    for y in range(spw_y-ry-2,spw_y+ry+3):
        for x in range(spw_x-rx-2,spw_x+rx+3):
            q=((x-spw_x)/rx)**2+((y-spw_y)/ry)**2
            if 0.82 <= q <= 1.22:
                speedway_track[y][x]=1
                road[y][x]=1
    # Add the short access spur using the same verified raster line.
    x0,y0=spw_x-rx-1,spw_y; x1,y1=access_target
    dx,dy=abs(x1-x0),abs(y1-y0); sx=1 if x0<x1 else -1; sy=1 if y0<y1 else -1
    err=dx-dy; x,y=x0,y0
    while True:
        road[y][x]=1
        if (x,y)==(x1,y1): break
        e2=2*err
        if e2>-dy: err-=dy; x+=sx
        if e2<dx: err+=dx; y+=sy
    # Add the oval and its access spur to the actual AI road graph.  The
    # connection endpoint is an existing County road-graph node, not merely
    # a visually nearby raster road cell.
    entry_idx=len(nodes)
    nodes.append([int((spw_x-rx-1)*SUB+SUB//2),int(spw_y*SUB+SUB//2)])
    loop_indices=[]
    for k in range(8):
        angle=2.0*math.pi*k/8.0
        px=int((spw_x+rx*math.cos(angle))*SUB+SUB//2)
        py=int((spw_y+ry*math.sin(angle))*SUB+SUB//2)
        loop_indices.append(len(nodes))
        nodes.append([px,py])
    links.extend([[-1]*6 for _ in range(9)])
    def connect_graph(a_idx,b_idx):
        if b_idx not in links[a_idx]:
            try: slot=links[a_idx].index(-1)
            except ValueError: raise ValueError(f"Speedway graph node {a_idx} exceeds six connections")
            links[a_idx][slot]=b_idx
        if a_idx not in links[b_idx]:
            try: slot=links[b_idx].index(-1)
            except ValueError: raise ValueError(f"Speedway graph node {b_idx} exceeds six connections")
            links[b_idx][slot]=a_idx
    connect_graph(entry_idx,access_graph_node)
    connect_graph(entry_idx,loop_indices[0])
    for k in range(8):
        connect_graph(loop_indices[k],loop_indices[(k+1)%8])
    # Fail the candidate build if the generated oval is not truly reachable
    # from the existing County graph or if any loop segment is one-way.
    if access_graph_node not in links[entry_idx]:
        raise ValueError("Speedway entrance is not linked to the County road graph")
    for k in range(8):
        nxt=loop_indices[(k+1)%8]
        if nxt not in links[loop_indices[k]] or loop_indices[k] not in links[nxt]:
            raise ValueError("Speedway oval contains a missing or one-way graph segment")
    reachable={access_graph_node}; stack=[access_graph_node]
    while stack:
        u=stack.pop()
        for v in links[u]:
            if v>=0 and v not in reachable:
                reachable.add(v); stack.append(v)
    if any(i not in reachable for i in [entry_idx]+loop_indices):
        raise ValueError("one or more Speedway gameplay nodes are disconnected")
    if len(reachable) != len(nodes):
        raise ValueError(
            f"runtime road graph is disconnected: {len(reachable)} of {len(nodes)} nodes reachable"
        )
    frontage_walk=build_frontage_walk_grid(road,building,water,rail,speedway_track)
    ground=[["T_GRASS"]*SIZE for _ in range(SIZE)]
    style_grid=[[0]*SIZE for _ in range(SIZE)]
    for y in range(SIZE):
        for x in range(SIZE):
            # County road centerlines must win over hydro/rail masks at
            # mapped bridge and grade-crossing cells. Otherwise a real road
            # graph edge can exist in the AI network while the rendered and
            # drivable surface underneath it is still water or track ballast.
            if speedway_track[y][x]: ground[y][x]="T_DIRT_TRACK"
            elif road[y][x]: ground[y][x]="T_ROAD"
            elif water[y][x]: ground[y][x]="T_WATER0"
            elif rail[y][x]: ground[y][x]="T_RAIL"
            elif building[y][x]: style_grid[y][x]=1+((x*37+y*71+(x*y)%97)%97)
            elif frontage_walk[y][x]: ground[y][x]="T_WALK"
    controls={}
    with Path(a.controls).open(newline="",encoding="utf-8") as f:
        for row in csv.DictReader(f):
            e,n=Transformer.from_crs(4326,32618,always_xy=True).transform(float(row["longitude"]),float(row["latitude"]))
            controls[row["name"]]=(max(0,min(511,(e-anchor[0]+RADIUS)/MPT)),max(0,min(511,(anchor[1]+RADIUS-n)/MPT)))
    required=["Monument Square","Embassy Theatre","Lewistown Station","Mitchell Field","Old Stone Arch Bridge"]
    if any(k not in controls for k in required): raise ValueError("one or more named landmark controls are missing")
    # Use the County-mask-validated synthetic oval position selected above.
    # Never overwrite it with coordinates from the old 1.2 km runtime map.
    spots=[controls["Monument Square"],speedway,controls["Mitchell Field"],controls["Embassy Theatre"],controls["Lewistown Station"],controls["Old Stone Arch Bridge"]]
    landmark_graph_distance = {}
    landmark_names = ["Monument Square","Middle Road Speedway","Mitchell Field",
                      "Embassy Theatre","Lewistown Station","Old Stone Arch Bridge"]
    for name, (lx, ly) in zip(landmark_names, spots):
        landmark_graph_distance[name] = round(min(
            math.hypot(node[0] / SUB - lx, node[1] / SUB - ly) for node in nodes
        ), 2)
    # Compute actual shortest driving-network distances from the Monument Square
    # spawn anchor to each landmark's nearest graph node. These are graph path
    # lengths, not straight-line proximity estimates.
    landmark_nearest_node = {}
    landmark_access_distance = {}
    for name, (lx, ly) in zip(landmark_names, spots):
        nearest = min(
            range(len(nodes)),
            key=lambda i: math.hypot(nodes[i][0] / SUB - lx, nodes[i][1] / SUB - ly)
        )
        landmark_nearest_node[name] = nearest
        # Include the off-network connector from the landmark coordinate to
        # its nearest drivable graph node. Without this access leg, comparing
        # graph-node-to-graph-node distance against landmark-to-landmark
        # straight-line distance can produce an impossible short route.
        landmark_access_distance[name] = math.hypot(
            nodes[nearest][0] / SUB - lx, nodes[nearest][1] / SUB - ly
        )
    spawn_node = landmark_nearest_node["Monument Square"]
    route_distance = {spawn_node: 0.0}
    queue = [(0.0, spawn_node)]
    while queue:
        distance, u = heapq.heappop(queue)
        if distance != route_distance.get(u):
            continue
        ux, uy = nodes[u]
        for v in links[u]:
            if v < 0:
                continue
            vx, vy = nodes[v]
            candidate_distance = distance + math.hypot(vx - ux, vy - uy) / SUB
            if candidate_distance < route_distance.get(v, float("inf")):
                route_distance[v] = candidate_distance
                heapq.heappush(queue, (candidate_distance, v))
    landmark_route_distance = {
        name: round(
            landmark_access_distance["Monument Square"]
            + route_distance[node_id]
            + landmark_access_distance[name], 2
        )
        for name, node_id in landmark_nearest_node.items()
        if node_id in route_distance
    }
    # Measure every landmark-to-landmark drive, not only each landmark's
    # route from downtown. This exposes remote-sector detours and accidental
    # graph breaks that a single-origin distance table can conceal.
    landmark_pairwise_route_distance = {}
    for source_name, source_node in landmark_nearest_node.items():
        distances = {source_node: 0.0}
        pending = [(0.0, source_node)]
        while pending:
            distance, u = heapq.heappop(pending)
            if distance != distances.get(u):
                continue
            ux, uy = nodes[u]
            for v in links[u]:
                if v < 0:
                    continue
                vx, vy = nodes[v]
                candidate_distance = distance + math.hypot(vx - ux, vy - uy) / SUB
                if candidate_distance < distances.get(v, float("inf")):
                    distances[v] = candidate_distance
                    heapq.heappush(pending, (candidate_distance, v))
        landmark_pairwise_route_distance[source_name] = {
            target_name: round(
                landmark_access_distance[source_name]
                + distances[target_node]
                + landmark_access_distance[target_name], 2
            )
            for target_name, target_node in landmark_nearest_node.items()
            if target_node in distances
        }
    if any(set(routes) != set(landmark_names)
           for routes in landmark_pairwise_route_distance.values()):
        raise ValueError("one or more landmarks have no drivable route to every other landmark")
    if set(landmark_route_distance) != set(landmark_names):
        missing = sorted(set(landmark_names) - set(landmark_route_distance))
        raise ValueError("one or more landmarks have no drivable graph route from Monument Square: " + ", ".join(missing))
    out=Path(a.out_dir); out.mkdir(parents=True,exist_ok=True)
    header=f'''#ifndef LEWISTOWN_MAP_DATA_CANDIDATE_H
#define LEWISTOWN_MAP_DATA_CANDIDATE_H
#include <stdint.h>
#define MAP_W 512
#define MAP_H 512
{world_scale_define()}
#define N_NODES {len(nodes)}
#define GIS_CORE_NODES {gis_core_nodes}
#define TRAIN_N 1
#define RAIL_N 1
#define N_STYLES 98
#define N_PICKUPS 1
#define N_PARKED 1
#define N_PLACES 6
extern const uint8_t map_a[MAP_H][MAP_W], map_b[MAP_H][MAP_W], map_street[MAP_H/2][MAP_W/2];
extern const uint16_t train_x[TRAIN_N],train_y[TRAIN_N],rail_x[RAIL_N],rail_y[RAIL_N];
extern const uint8_t style_h[256],style_roof[256],style_wall[256];
#define MAP_HT(x,y) style_h[map_b[y][x]]
#define MAP_GROUND(x,y) (map_a[y][x] & 63)
#define MAP_DECO(x,y) (map_a[y][x] >> 6)
#define MAP_ROOF(x,y) style_roof[map_b[y][x]]
#define MAP_WALL(x,y) style_wall[map_b[y][x]]
extern const uint16_t node_pos[N_NODES][2];
extern const int16_t node_link[N_NODES][6];
extern const char *const street_name[222],*const spot_name[6],*const svc_name[5],*const place_name[N_PLACES];
extern const uint16_t spot_pos[6][2],svc_pos[5][2],pickup_pos[N_PICKUPS][3],place_pos[N_PLACES][3];
extern const int16_t parked_pos[N_PARKED][4];
#define MON_X {int(spots[0][0])}
#define MON_Y {int(spots[0][1])}
/* Candidate courthouse location is unverified. Do not reuse the Embassy Theatre pin for the legacy courthouse belfry. */
#define COURT_X -1
#define COURT_Y -1
#define START_X {int(spots[0][0])}
#define START_Y {int(spots[0][1])}
#define SPW_X {int(speedway[0])}
#define SPW_Y {int(speedway[1])}
#define SPW_RX 832
#define SPW_RY 384
#endif
'''
    (out/"map_data_candidate.h").write_text(header)
    old=Path(a.legacy_source).read_text()
    style_decls="\n".join(style_decl(old,n) for n in ("style_h","style_roof","style_wall"))
    c=['#include <stdint.h>','#include "tiles.h"','#include "map_data_candidate.h"',style_decls]
    c.append("const uint8_t map_a[MAP_H][MAP_W] = "+grid_rows(ground,str)+";")
    c.append("const uint8_t map_b[MAP_H][MAP_W] = "+grid_rows(style_grid, str)+";")
    c.append("const uint8_t map_street[MAP_H/2][MAP_W/2] = "+grid_rows(street_grid, str)+";")
    c.append("const uint16_t train_x[TRAIN_N]={0},train_y[TRAIN_N]={0},rail_x[RAIL_N]={0},rail_y[RAIL_N]={0};")
    c.append("const uint16_t node_pos[N_NODES][2]={"+",".join("{%d,%d}"%tuple(p) for p in nodes)+"};")
    c.append("const int16_t node_link[N_NODES][6]={"+",".join("{"+",".join(map(str,row))+"}" for row in links)+"};")
    c.append("const char *const street_name[222]={"+",".join(json.dumps(n, ensure_ascii=True) for n in street_names)+"};")
    c.append('const char *const spot_name[6]={"MONUMENT SQUARE","MIDDLE ROAD SPEEDWAY","MITCHELL FIELD","EMBASSY THEATRE","TRAIN STATION","STONE ARCH BRIDGE"};')
    c.append('const char *const svc_name[5]={"SURPLUS GUNS","BONY BODY SHOP","HOSPITAL","BONY HOUSE","BONY GARAGE"};')
    c.append('const char *const place_name[N_PLACES]={"MONUMENT SQUARE","EMBASSY THEATRE","LEWISTOWN STATION","MITCHELL FIELD","OLD STONE ARCH BRIDGE","MIDDLE ROAD SPEEDWAY"};')
    def pairs(items): return "{"+",".join("{%d,%d}"%(int(x),int(y)) for x,y in items)+"}"
    c.append("const uint16_t spot_pos[6][2]="+pairs(spots)+";")
    c.append("const uint16_t svc_pos[5][2]="+pairs([spots[0],spots[3],spots[4],spots[0],spots[0]])+";")
    c.append("const uint16_t pickup_pos[N_PICKUPS][3]={{0,0,0}};")
    c.append("const int16_t parked_pos[N_PARKED][4]={{0,%d,%d,0}};"%(int(spots[0][0]),int(spots[0][1])))
    c.append("const uint16_t place_pos[N_PLACES][3]={"+",".join("{%d,%d,1}"%(int(x),int(y)) for x,y in [spots[0],spots[3],spots[4],spots[2],spots[5],spots[1]])+"};")
    (out/"map_data_candidate.c").write_text("\n".join(c)+"\n")
    elev=terrain["elevation_m"]
    dm=[[int(round(float(v)*10)) for v in row] for row in elev]
    th=["#ifndef LEWISTOWN_TERRAIN_CANDIDATE_H","#define LEWISTOWN_TERRAIN_CANDIDATE_H",f"#define TERRAIN_GRID_W {terrain['grid_width']}",f"#define TERRAIN_GRID_H {terrain['grid_height']}","#define TERRAIN_BASE_ELEVATION_M 0.0f","#define TERRAIN_MAP_METERS 5000.0f","static const short terrain_elev_dm[TERRAIN_GRID_H][TERRAIN_GRID_W] = "+grid_rows(dm,str)+";","#endif"]
    (out/"terrain_data_candidate.h").write_text("\n".join(th)+"\n")
    imagery_crosscheck = "USDA NAIP 2022" in a.imagery_source
    alignment_mode = "county_gis_plus_independent_naip_2022_visual_crosscheck" if imagery_crosscheck else "county_gis_plus_county_orthophoto_only"
    manifest={"status":"estimated_game_scale_map_accepted","alignment_mode":alignment_mode,"alignment_verified":False,"runtime_integration_authorized":True,"preview_build_enabled":True,"preview_runtime_selection":"default_when_candidate_generated","production_promotion_authorized":True,"terrain_baking_authorized":True,"geodetic_certification":"pending_independent_survey_control","rollback":"make LEGACY_MAP=1","extent_m":[5000,5000],"metres_per_tile":MPT,"projection":"EPSG:32618","origin":{"name":"Monument Square","longitude":-77.57488,"latitude":40.59761},"orientation":"north-up; +X east; row 0 north","alignment_reference":f"County GIS roads/buildings plus {a.imagery_source}, anchored at Monument Square","alignment_verified":False,"runtime_integration_gate":"estimated_game_scale_alignment_accepted_with_legacy_rollback","road_graph_nodes":len(nodes),"road_graph_connected_nodes":len(reachable),"road_graph_connected":len(reachable)==len(nodes),"road_graph_edges":sum(len(x) for x in links)//2,"discarded_disconnected_graph_components":len(comps)-1,"landmark_nearest_graph_node_distance_tiles":landmark_graph_distance,"landmark_route_distance_from_monument_tiles":landmark_route_distance,"landmark_pairwise_route_distance_tiles":landmark_pairwise_route_distance,"road_tiles":sum(map(sum,road)),"building_tiles":sum(map(sum,building)),"frontage_sidewalk_tiles":sum(map(sum,frontage_walk)),"water_tiles":sum(map(sum,water)),"rail_tiles":sum(map(sum,rail)),"street_name_count":sum(1 for name in street_names if name),"street_names":street_names,"terrain_vertices":terrain["valid_vertex_count"],"terrain_vertical_datum":terrain["vertical_datum"],"landmarks":{k:[round(v[0],2),round(v[1],2)] for k,v in zip(["Monument Square","Middle Road Speedway","Mitchell Field","Embassy Theatre","Lewistown Station","Old Stone Arch Bridge"],spots)},"runtime_map_modified":False,"runtime_map_compiled_when_candidate_present":True,"limitations":[f"Game-scale alignment is estimated from the Monument Square anchor and {a.imagery_source}; it is not survey-certified","OSM water/rail features are supplemental and require orthophoto review","building cells use procedural facade styles until landmark-specific modeling","Middle Road Speedway is a synthetic oval placed in a County-mask-verified open area and connected to the nearest mapped road; it is not a real-world map feature"],"speedway_extension":{"center_tile":[spw_x,spw_y],"oval_radii_tiles":[rx,ry],"access_road_endpoint_tile":list(access_target),"track_tiles":sum(map(sum,speedway_track)),"terrain_relief_m":round(speedway_relief_m,3),"mean_elevation_m":round(speedway_mean_elevation_m,3)}}
    (out/"lewistown_runtime_map_candidate_manifest.json").write_text(json.dumps(manifest,indent=2)+"\n")
    # Generate a repeatable close-range camera pass for every named landmark.
    # These are visual scene checks only; they do not claim independent
    # georeferencing accuracy or authorize runtime-map promotion.
    landmark_scene_names=["monument-square","middle-road-speedway","mitchell-field","embassy-theatre","lewistown-station","old-stone-arch-bridge"]
    landmark_scene_checks=[]
    smoke_lines=["terrain-attitude-audit","traffic-audit","traffic-spawn 5","run 90 0 0 0","traffic-check",
                 "carat 256.5 259.5 3.14159","mark-position","run 120 0 0 1",
                 "expect-moved 5","time 12","shot artifacts/candidate-overview.ppm"]
    # Exercise actual player-car movement on the County road graph near
    # Monument Square, not just static camera placement. Start at the nearest
    # mapped junction and follow one of its real connected road edges.
    monument_node = landmark_nearest_node["Monument Square"]
    monument_neighbor = next((v for v in links[monument_node] if v >= 0), None)
    if monument_neighbor is None:
        raise ValueError("Monument Square road node has no drivable neighbor")
    mx,my = nodes[monument_node]
    nx,ny = nodes[monument_neighbor]
    downtown_yaw = math.atan2(nx-mx, ny-my)
    smoke_lines.extend([
        f"carat {mx/(SUB*1.0):.4f} {my/(SUB*1.0):.4f} {downtown_yaw:.5f}",
        "mark-position", "run 30 0 0 1", "expect-moved 0.75",
        "shot artifacts/candidate-downtown-driving.ppm"
    ])
    # Repeat the same real-edge movement test at the other mapped town
    # landmarks. This checks that remote sectors are drivable, not merely
    # visible in a static camera screenshot.
    for landmark_key, scene_key in [
        ("Mitchell Field", "mitchell-field"),
        ("Embassy Theatre", "embassy-theatre"),
        ("Lewistown Station", "lewistown-station"),
        ("Old Stone Arch Bridge", "old-stone-arch-bridge"),
        ("Middle Road Speedway", "middle-road-speedway"),
    ]:
        road_node = landmark_nearest_node[landmark_key]
        road_neighbor = next((v for v in links[road_node] if v >= 0), None)
        if road_neighbor is None:
            raise ValueError(f"{landmark_key} road node has no drivable neighbor")
        ax, ay = nodes[road_node]
        bx, by = nodes[road_neighbor]
        edge_yaw = math.atan2(bx-ax, by-ay)
        smoke_lines.extend([
            f"carat {ax/(SUB*1.0):.4f} {ay/(SUB*1.0):.4f} {edge_yaw:.5f}",
            "mark-position", "run 30 0 0 1", "expect-moved 0.75",
            f"shot artifacts/candidate-{scene_key}-driving.ppm"
        ])
    # Sample real connected-road edges across a 4x4 grid of the complete
    # runtime extent. Landmark checks alone can miss a broken outer sector;
    # these deterministic samples exercise ordinary rural and suburban roads.
    sector_samples = []
    sector_w = SIZE / 4.0
    for sy in range(4):
        for sx in range(4):
            cx = (sx + 0.5) * sector_w
            cy = (sy + 0.5) * sector_w
            candidates = []
            for ni, (px, py) in enumerate(nodes):
                if not links[ni] or all(v < 0 for v in links[ni]):
                    continue
                tx, ty = px / SUB, py / SUB
                if sx * sector_w <= tx < (sx + 1) * sector_w and sy * sector_w <= ty < (sy + 1) * sector_w:
                    degree = sum(v >= 0 for v in links[ni])
                    # Prefer junctions with multiple connected choices, then
                    # choose the node nearest the centre of its map sector.
                    candidates.append((-degree, math.hypot(tx-cx, ty-cy), ni))
            if candidates:
                _, _, ni = min(candidates)
                px, py = nodes[ni]
                neighbor = next((v for v in links[ni] if v >= 0), None)
                if neighbor is None:
                    continue
                qx, qy = nodes[neighbor]
                yaw = math.atan2(qx-px, qy-py)
                sector_samples.append({
                    "sector": [sx, sy], "node": ni,
                    "tile": [round(px/SUB, 3), round(py/SUB, 3)],
                    "neighbor": neighbor,
                })
                smoke_lines.extend([
                    f"carat {px/(SUB*1.0):.4f} {py/(SUB*1.0):.4f} {yaw:.5f}",
                    "mark-position", "run 30 0 0 1", "expect-moved 0.75",
                ])
    sector_ids = [tuple(sample["sector"]) for sample in sector_samples]
    if len(sector_ids) != len(set(sector_ids)):
        raise ValueError("full-map road movement coverage contains duplicate sectors")
    # A connected graph alone does not prove that the whole 5 km map can be
    # driven. Require at least 12 of the 16 sectors to have a real road edge
    # exercised by the host smoke script; remaining sectors may be road-free.
    if len(sector_samples) < 12:
        raise ValueError(
            f"full-map road movement coverage too sparse: {len(sector_samples)} of 16 sectors"
        )
    manifest["full_map_drive_smoke_sectors"] = sector_samples
    manifest["full_map_drive_smoke_sector_count"] = len(sector_samples)
    manifest["full_map_drive_smoke_sector_grid"] = [4, 4]
    for name,(lx,ly) in zip(landmark_scene_names,spots):
        # Find a clear south-side observation tile. A fixed offset can still
        # land inside a neighboring building, water channel, or rail corridor.
        # Prefer the mapped frontage sidewalk; otherwise use clear open ground.
        camera_x,camera_y,on_sidewalk=choose_landmark_camera_tile(
            lx,ly,building,water,rail,speedway_track,road,frontage_walk)
        yaw=3.14159265
        expected_x=camera_x*MPT
        expected_z=camera_y*MPT
        smoke_lines.extend([
            f"tp {camera_x:.3f} {camera_y:.3f} {yaw:.5f}",
            f"expect {expected_x-0.05:.3f} {expected_x+0.05:.3f} {expected_z-0.05:.3f} {expected_z+0.05:.3f}",
            f"shot artifacts/landmark-{name}.ppm"
        ])
        landmark_scene_checks.append({"name":name,"landmark_tile":[round(lx,3),round(ly,3)],"camera_tile":[round(camera_x,3),round(camera_y,3)],"camera_yaw_rad":yaw,"camera_on_frontage_sidewalk":on_sidewalk,"image":f"landmark-{name}.ppm"})
    smoke="\n".join(smoke_lines)+"\n"
    (out/"host-smoke-candidate.script").write_text(smoke)
    manifest["landmark_scene_checks"]=landmark_scene_checks
    (out/"lewistown_runtime_map_candidate_manifest.json").write_text(json.dumps(manifest,indent=2)+"\n")
    print(json.dumps(manifest,indent=2))
if __name__=="__main__": main()
