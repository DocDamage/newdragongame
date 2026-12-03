"""Build and revalidate five independent normal-view ArenaPreview receipts.

Each input must be a complete, unmodified single-view run. No editor or game asset
is opened for writing. Aggregate and visual-review records are separate artifacts.
"""
import argparse
import binascii
import hashlib
import json
from pathlib import Path
import struct
import zlib
import southeast_arena_apply_guard as guard


def png_pixels(path):
    """Validate chunks and hash decoded RGB/RGBA pixels without external libraries."""
    data = Path(path).read_bytes()
    assert data[:8] == b'\x89PNG\r\n\x1a\n'
    pos, chunks, ended = 8, [], False
    while pos < len(data):
        assert pos + 12 <= len(data)
        size = struct.unpack('>I', data[pos:pos + 4])[0]
        kind, body = data[pos + 4:pos + 8], data[pos + 8:pos + 8 + size]
        assert pos + 12 + size <= len(data)
        stored = struct.unpack('>I', data[pos + 8 + size:pos + 12 + size])[0]
        assert (binascii.crc32(kind + body) & 0xffffffff) == stored
        chunks.append((kind, body))
        pos += 12 + size
        if kind == b'IEND':
            ended = True
            break
    assert ended and pos == len(data) and chunks[0][0] == b'IHDR' and len(chunks[0][1]) == 13
    width, height, depth, color, compression, filtering, interlace = struct.unpack('>IIBBBBB', chunks[0][1])
    assert depth == 8 and color in (2, 6) and compression == filtering == interlace == 0
    channels = 3 if color == 2 else 4
    encoded = zlib.decompress(b''.join(body for kind, body in chunks if kind == b'IDAT'))
    stride = width * channels
    assert len(encoded) == height * (stride + 1)
    previous = bytearray(stride)
    pixels = hashlib.sha256()
    for y in range(height):
        off = y * (stride + 1)
        mode = encoded[off]
        assert mode <= 4
        source, current = encoded[off + 1:off + 1 + stride], bytearray(stride)
        for i, byte in enumerate(source):
            left = current[i - channels] if i >= channels else 0
            up = previous[i]
            upper_left = previous[i - channels] if i >= channels else 0
            if mode == 0: predictor = 0
            elif mode == 1: predictor = left
            elif mode == 2: predictor = up
            elif mode == 3: predictor = (left + up) // 2
            else:
                p = left + up - upper_left
                pa, pb, pc = abs(p - left), abs(p - up), abs(p - upper_left)
                predictor = left if pa <= pb and pa <= pc else (up if pb <= pc else upper_left)
            current[i] = (byte + predictor) & 255
        pixels.update(current)
        previous = current
    return {'dimensions': [width, height], 'channels': channels, 'decoded_pixel_sha256': pixels.hexdigest().upper()}


def build_data(project, headless_path, report_paths):
    project = Path(project).resolve()
    directory = (project / 'Saved/PlanVerification').resolve()
    preflight_path = directory / guard.PREFLIGHT_NAME
    assert guard.digest(preflight_path) == guard.PREFLIGHT_SHA
    preflight = guard.load(preflight_path)
    before = guard.digest(project / 'Content/Scaleborn/World/Locations/LV_SoutheastCoast.umap')
    assert before == guard.MAP_SHA == preflight['map_before_sha256'] == preflight['map_after_sha256']
    scripts = {name: guard.digest(project / 'Scripts' / name) for name in guard.SCRIPTS}
    assets = preflight['asset_sha256']
    assert len(assets) == 25
    for asset, sha in assets.items():
        assert guard.digest(guard.package_file(project, asset)) == sha, asset
    headless_path = Path(headless_path).resolve()
    assert headless_path.parent == directory
    headless, head_wrapper = guard.verify_preview(project, headless_path, False, before, preflight,
                                                    guard.PREFLIGHT_SHA, scripts, assets)
    assert not headless.get('rendered_views') and not head_wrapper.get('ArenaCaptureView')
    assert len(report_paths) == 5 and len({str(Path(p).resolve()) for p in report_paths}) == 5
    entries = {}
    geometry_keys = ('angular_range_deg', 'sector_joins', 'closed_sections', 'triangles', 'top_cm',
                     'minimum_side_terrain_embed_cm', 'largest_foundation_height_cm', 'uv_source', 'collision', 'material')
    sand_keys = ('source_vertex_count', 'source_triangle_count', 'uv_channels', 'active_material',
                 'certified_source_drape', 'collision')
    for supplied in report_paths:
        path = Path(supplied).resolve()
        assert path.parent == directory and path != headless_path
        row, wrapper = guard.verify_preview(project, path, True, before, preflight, guard.PREFLIGHT_SHA, scripts, assets)
        for key in ('EditorExecutableSha256', 'GameModuleSha256', 'ArenaSerialAssetCompilation', 'RequestedLoaderSettings'):
            assert wrapper[key] == head_wrapper[key]
        name = wrapper['ArenaCaptureView']
        assert name in guard.VIEWS and name not in entries and row['requested_rendered_view'] == name
        assert not wrapper['CompactArenaPreview'], 'Only ordinary full-resolution D3D12 evidence is accepted'
        views = row['rendered_views']
        assert len(views) == 1 and Path(views[0]['image']).stem == name
        image = Path(views[0]['image']).resolve()
        assert image.parent == Path(wrapper['CaptureDirectory']).resolve()
        assert image.parent.parent == directory and image.parent.name == path.stem + '-frames'
        pixels = png_pixels(image)
        assert pixels['dimensions'] == [1280, 720]
        assert views[0]['reference_floor']['expected_floor'] and not views[0]['reference_floor']['initial_overlap']
        assert row['moved_actor_poses'] == headless['moved_actor_poses']
        assert all(row['sand'][key] == headless['sand'][key] for key in sand_keys)
        for ring in ('outer', 'inner'):
            assert all(row['footings'][ring][key] == headless['footings'][ring][key] for key in geometry_keys)
        assert all(site['owner5_reference'] and abs(site['marker_minus_ground_cm']) < .35
                   for site in row['trial_sites'].values())
        entries[name] = {'report': str(path), 'report_sha256': guard.digest(path),
                         'host_receipt_sha256': guard.digest(path.with_name(path.stem + '-receipt.json')),
                         'image': str(image), 'image_sha256': guard.digest(image), **pixels,
                         'rider_position_cm': views[0]['rider_position_cm'], 'camera_position_cm': views[0]['camera_position_cm'],
                         'camera_rotation_deg': views[0]['camera_rotation_deg'], 'reference_floor': views[0]['reference_floor']}
    assert set(entries) == guard.VIEWS
    return {'operation': 'ArenaPreviewAggregate', 'passed': True, 'map_sha256': before,
            'preflight_sha256': guard.PREFLIGHT_SHA, 'headless_report': str(headless_path),
            'headless_sha256': guard.digest(headless_path), 'headless_host_receipt_sha256': guard.digest(
                headless_path.with_name(headless_path.stem + '-receipt.json')),
            'preview_script_sha256': scripts, 'editor_executable_sha256': head_wrapper['EditorExecutableSha256'],
            'game_module_sha256': head_wrapper['GameModuleSha256'],
            'arena_serial_asset_compilation': head_wrapper['ArenaSerialAssetCompilation'],
            'requested_loader_settings': head_wrapper['RequestedLoaderSettings'], 'entries': entries}


def validate_aggregate(project, aggregate_path, headless_path, before, preflight, preflight_sha, scripts, assets):
    aggregate_path = Path(aggregate_path).resolve()
    directory = (Path(project).resolve() / 'Saved/PlanVerification').resolve()
    assert aggregate_path.parent == directory and aggregate_path.name.startswith('SoutheastArenaPreviewAggregate-')
    data = guard.load(aggregate_path)
    assert data['operation'] == 'ArenaPreviewAggregate' and data['passed']
    assert Path(data['headless_report']).resolve() == Path(headless_path).resolve()
    assert data['map_sha256'] == before and data['preflight_sha256'] == preflight_sha
    assert data['preview_script_sha256'] == scripts
    rebuilt = build_data(project, headless_path, [data['entries'][name]['report'] for name in sorted(guard.VIEWS)])
    assert rebuilt == data, 'Aggregate or one of its inputs changed'
    return [{'image': data['entries'][name]['image']} for name in sorted(guard.VIEWS)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--project', required=True)
    parser.add_argument('--headless', required=True)
    parser.add_argument('--report', required=True, action='append', help='Supply exactly five single-view reports')
    parser.add_argument('--output', required=True)
    args = parser.parse_args()
    project = Path(args.project).resolve()
    output = Path(args.output).resolve()
    assert output.parent == (project / 'Saved/PlanVerification').resolve()
    assert output.name.startswith('SoutheastArenaPreviewAggregate-') and output.suffix == '.json' and not output.exists()
    data = build_data(project, args.headless, args.report)
    with output.open('x', encoding='utf-8') as stream:
        json.dump(data, stream, indent=2)
    print(output)


if __name__ == '__main__':
    main()
