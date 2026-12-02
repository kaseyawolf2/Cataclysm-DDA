#include <algorithm>
#include <array>
#include <sstream>
#include <string>

#include "activity_actor_definitions.h"
#include "avatar.h"
#include "calendar.h"
#include "cata_catch.h"
#include "flexbuffer_json.h"
#include "game.h"
#include "item.h"
#include "json.h"
#include "json_loader.h"
#include "map_helpers.h"
#include "player_activity.h"
#include "player_helpers.h"
#include "type_id.h"
#include "veh_type.h"
#include "vehicle.h"

TEST_CASE( "vehicle_part_deck_and_ramp_offsets_save_round_trip", "[vehicle][ramp][save]" )
{
    const vpart_id frame( "frame" );
    vehicle_part original( frame, item( frame->base_item, calendar::turn_zero ) );
    original.mount = point_rel_ms( 3, -2 );

    // Old saves omit both zero values.  Deck and ramp offsets must be independent.
    for( const int deck : std::array<int, 3>{ -1, 0, 1 } ) {
        for( const int ramp : std::array<int, 3>{ -1, 0, 1 } ) {
            CAPTURE( deck, ramp );
            original.mount_z = deck;
            original.precalc[0].z() = deck + ramp;
            original.precalc[1].z() = deck + ramp;

            std::ostringstream out;
            JsonOut json( out );
            original.serialize( json );
            JsonValue value = json_loader::from_string( out.str() );
            JsonObject object = value.get_object();
            CHECK( object.has_member( "mount_dz" ) == ( deck != 0 ) );
            CHECK( object.has_member( "z_offset" ) == ( ramp != 0 ) );

            vehicle_part loaded;
            // Loading a legacy save must reset even a previously nonzero deck.
            loaded.mount_z = 7;
            loaded.deserialize( object );
            CHECK( loaded.mount == original.mount );
            CHECK( loaded.mount_z == deck );
            CHECK( loaded.precalc[0].z() == deck + ramp );
            CHECK( loaded.precalc[1].z() == deck + ramp );
        }
    }
}

TEST_CASE( "legacy_vehicle_frame_on_a_ramp_loads_on_deck_zero", "[vehicle][deck][ramp][save]" )
{
    // Keep the pre-deck record independent of the current writer.
    const std::string legacy = R"({
        "id": "frame", "base": { "typeid": "frame" }, "direction": 0,
        "mount_dx": 2, "mount_dy": -1, "z_offset": 1
    })";
    vehicle_part part;
    part.deserialize( json_loader::from_string( legacy ).get_object() );
    CHECK( part.info().id == vpart_id( "frame" ) );
    CHECK( part.mount_pos_3d() == tripoint_rel_ms( 2, -1, 0 ) );
    CHECK( part.precalc[0].z() == 1 );
    CHECK( part.precalc[1].z() == 1 );
}

TEST_CASE( "vehicle_install_stacked_frames", "[vehicle][deck]" )
{
    const vpart_id frame( "frame" );
    vehicle veh( vproto_id( "none" ) );
    map &here = get_map();
    const tripoint_rel_ms lower( 0, 0, 0 );
    const tripoint_rel_ms upper( 0, 0, 1 );
    const int bottom = veh.install_part( here, lower, frame );
    REQUIRE( bottom >= 0 );
    REQUIRE_FALSE( veh.can_mount( tripoint_rel_ms( 0, 0, 2 ), *frame ).success() );
    const int top = veh.install_part( here, upper, frame );
    REQUIRE( top >= 0 );
    CHECK_FALSE( veh.can_mount( upper, *frame ).success() );
    for( bool cached : { false, true } ) {
        CHECK( veh.parts_at_relative( lower, cached ) == std::vector<int>{ bottom } );
        CHECK( veh.parts_at_relative( upper, cached ) == std::vector<int>{ top } );
    }
    CHECK( veh.abs_part_pos( top ) == veh.abs_part_pos( bottom ) + tripoint::above );
    const int cellar = veh.install_part( here, tripoint_rel_ms::below, frame );
    REQUIRE( cellar >= 0 );
    CHECK( veh.abs_part_pos( cellar ) == veh.abs_part_pos( bottom ) + tripoint::below );
    CHECK_FALSE( veh.can_unmount( veh.part( bottom ), false ).success() );
    CHECK( veh.can_unmount( veh.part( cellar ), false ).success() );

    // A wreck with two frames on one tile takes overlap damage. Stacked decks are distinct tiles.
    const int hp = veh.part( top ).hp();
    veh.damage_all_parts( 0, 0, 0, point_rel_ms::zero, 0 );
    CHECK( veh.part( top ).hp() == hp );
    CHECK( veh.part( bottom ).hp() == hp );
}

TEST_CASE( "vehicle_decks_move_and_carry_passengers", "[vehicle][deck]" )
{
    clear_avatar();
    clear_map_without_vision();
    map &here = get_map();
    avatar &rider = get_avatar();
    const tripoint_bub_ms start( 60, 60, 0 );
    const vpart_id frame( "frame" );
    const vpart_id ladder( "deck_ladder" );
    const tripoint_rel_ms lower( 1, 0, 0 );
    const tripoint_rel_ms upper( 1, 0, 1 );
    vehicle *veh = here.add_vehicle( vproto_id( "none" ), start, 0_degrees );
    REQUIRE( veh != nullptr );
    REQUIRE( veh->install_part( here, tripoint_rel_ms::zero, frame ) >= 0 );
    const int bottom = veh->install_part( here, lower, frame );
    REQUIRE( bottom >= 0 );
    const int top = veh->install_part( here, upper, frame );
    REQUIRE( top >= 0 );
    REQUIRE( veh->install_part( here, lower, ladder ) >= 0 );
    REQUIRE( veh->install_part( here, upper, ladder ) >= 0 );
    here.add_vehicle_to_cache( veh );

    SECTION( "upper and lower cargo process items on their own decks" ) {
        for( const auto &mount : { lower + point::east, upper + point::east } ) {
            REQUIRE( veh->install_part( here, mount, frame ) >= 0 );
            const int trunk = veh->install_part( here, mount, vpart_id( "trunk" ) );
            REQUIRE( trunk >= 0 );
            const item food( itype_id( "apple" ) );
            REQUIRE( veh->add_item( here, veh->part( trunk ), food ) );
        }
        const auto active = veh->active_items.get();
        for( const auto &mount : { lower + point::east, upper + point::east } ) {
            CHECK( std::count_if( active.begin(), active.end(), [&]( const item_reference &ref ) {
                return ref.location == mount && ref.item_ref->typeId() == itype_id( "apple" );
            } ) == 1 );
        }
    }

    SECTION( "an upper-deck rack unloads its carried frame at the original height" ) {
        const int rack = veh->install_part( here, upper, vpart_id( "bike_rack" ) );
        REQUIRE( rack >= 0 );
        const auto beside = veh->bub_part_pos( here, rack ) + tripoint::east;
        vehicle *cart = here.add_vehicle( vproto_id( "none" ), beside, 0_degrees );
        REQUIRE( cart );
        cart->name = "cart";
        REQUIRE( cart->install_part( here, tripoint_rel_ms::zero, frame ) >= 0 );
        here.rebuild_vehicle_level_caches();
        const auto candidates = veh->find_vehicles_to_rack( &here, rack );
        REQUIRE( candidates.size() == 1 );
        REQUIRE( candidates.front().veh == cart );
        REQUIRE( veh->merge_rackable_vehicle( &here, cart, candidates.front().racks ) );
        REQUIRE( here.veh_at( beside ) );
        CHECK( &here.veh_at( beside )->vehicle() == veh );
        CHECK( here.veh_at( beside )->mount_pos_3d().z() == 1 );
        const auto loads = veh->find_vehicles_to_unrack( rack );
        REQUIRE( loads.size() == 1 );
        REQUIRE( veh->remove_carried_vehicle( here, loads.front().parts, loads.front().racks ) );
        const auto unloaded = here.veh_at( beside );
        REQUIRE( unloaded );
        CHECK( &unloaded->vehicle() != veh );
        CHECK( unloaded->mount_pos_3d() == tripoint_rel_ms::zero );
    }

    SECTION( "the construction activity builds a walkable extension on the chosen deck" ) {
        const auto extension = upper + point::east;
        const vpart_id support( "frame_wood_light_handle" );
        rider.setpos( here, start + tripoint::south );
        const auto supplies = rider.pos_bub( here );
        here.add_item_or_charges( supplies, item( support->base_item ) );
        here.add_item_or_charges( supplies, item( itype_id( "rope_6" ) ) );
        rider.invalidate_crafting_inventory();
        player_activity activity;
        vehicle_activity_actor install( VEHICLE_INSTALL, 10_minutes, veh, veh->abs_part_pos( top ),
                                        -extension, top, support );
        install.complete_vehicle( activity, rider );
        const auto built = veh->parts_at_relative( extension, true );
        REQUIRE( built.size() == 1 );
        CHECK( veh->part( built.front() ).info().id == support );
        CHECK( veh->parts_at_relative( tripoint_rel_ms( extension.xy(), 0 ), true ).empty() );
        const int aisle = veh->install_part( here, extension, vpart_id( "aisle" ) );
        REQUIRE( aisle >= 0 );
        here.add_vehicle_to_cache( veh );
        here.board_vehicle( veh->bub_part_pos( here, bottom ), &rider );
        REQUIRE( g->move_between_vehicle_decks( 1 ) );
        REQUIRE( g->walk_move( veh->bub_part_pos( here, aisle ) ) );
        CHECK( rider.pos_abs() == veh->abs_part_pos( aisle ) );
        CHECK( veh->get_passenger( aisle ) == &rider );
        REQUIRE( g->walk_move( veh->bub_part_pos( here, top ) ) );
        REQUIRE( g->move_between_vehicle_decks( -1 ) );
        here.unboard_vehicle( rider.pos_bub( here ) );
    }

    SECTION( "lowering over the edge releases the upper deck passenger" ) {
        const auto lip = veh->bub_part_pos( here, top ) + tripoint::east;
        here.ter_set( lip, ter_id( "t_open_air" ) );
        const auto landing = here.get_abs( lip + tripoint::below );
        int aisle = -1;
        SECTION( "onto pavement" ) {
            here.ter_set( here.get_bub( landing ), ter_id( "t_pavement" ) );
        }
        SECTION( "onto a lower deck aisle" ) {
            const auto extension = lower + point::east;
            REQUIRE( veh->install_part( here, extension, frame ) >= 0 );
            aisle = veh->install_part( here, extension, vpart_id( "aisle" ) );
            REQUIRE( aisle >= 0 );
            here.add_vehicle_to_cache( veh );
        }
        here.board_vehicle( veh->bub_part_pos( here, bottom ), &rider );
        REQUIRE( g->move_between_vehicle_decks( 1 ) );
        REQUIRE( veh->get_passenger( top ) == &rider );

        // The risk prompt is declined in test mode.
        const auto ledge = here.get_bub( landing + tripoint::above );
        g->climb_down_using( ledge, climbing_aid_id( "default" ) );
        REQUIRE( rider.pos_abs() == veh->abs_part_pos( top ) );
        REQUIRE( veh->get_passenger( top ) == &rider );

        // A grapnel makes the same ledge descent deterministic.
        rider.i_add( item( itype_id( "grapnel" ) ) );
        rider.set_dex_base( 20 );
        g->climb_down_using( ledge, climbing_aid_id( "item_grapnel" ), true );
        REQUIRE( rider.pos_abs() == landing );
        CHECK( veh->get_passenger( top ) == nullptr );
        CHECK( rider.in_vehicle == ( aisle >= 0 ) );
        if( aisle >= 0 ) {
            CHECK( veh->get_passenger( aisle ) == &rider );
        }
        REQUIRE( g->walk_move( veh->bub_part_pos( here, bottom ) ) );
        REQUIRE( g->move_between_vehicle_decks( 1 ) );
        CHECK( veh->get_passenger( top ) == &rider );
        REQUIRE( g->move_between_vehicle_decks( -1 ) );
        here.unboard_vehicle( rider.pos_bub( here ) );
    }

    SECTION( "a destroyed connection separates decks at their world positions" ) {
        const auto wing_mount = upper + point::east;
        const int wing = veh->install_part( here, wing_mount, frame );
        REQUIRE( wing >= 0 );
        const auto wing_pos = veh->abs_part_pos( wing );
        const auto base_pos = veh->abs_part_pos( bottom );
        here.add_vehicle_to_cache( veh );
        REQUIRE( veh->find_and_split_vehicles( here, { top } ) );
        here.rebuild_vehicle_level_caches();
        const auto detached = here.veh_at( wing_pos );
        REQUIRE( detached );
        CHECK( &detached->vehicle() != veh );
        CHECK( detached->mount_pos_3d() == tripoint_rel_ms::zero );
        REQUIRE( here.veh_at( base_pos ) );
        CHECK( &here.veh_at( base_pos )->vehicle() == veh );
    }

    SECTION( "a wall on the upper level hits the upper frame" ) {
        const auto ahead = tripoint_rel_ms::east;
        auto wall = veh->bub_part_pos( here, top ) + ahead;
        SECTION( "level ground" ) {
            here.ter_set( wall, ter_id( "t_wall" ) );
        }
        SECTION( "the ramp raises the deck into the obstacle" ) {
            here.ter_set( wall + tripoint::below, ter_id( "t_ramp_up_high" ) );
            wall += tripoint::above;
            here.ter_set( wall, ter_id( "t_wall" ) );
        }
        veh->precalc_mounts( 1, veh->face.dir(), point_rel_ms::zero );
        std::vector<veh_collision> colls;
        REQUIRE( veh->collision( here, colls, ahead, true ) );
        CHECK( std::any_of( colls.begin(), colls.end(), [top]( const veh_collision &c ) {
            return c.part == top;
        } ) );
    }

    SECTION( "rotation and displacement preserve the rider's deck" ) {
        here.board_vehicle( veh->bub_part_pos( here, bottom ), &rider );
        REQUIRE( g->move_between_vehicle_decks( 1 ) );
        REQUIRE( rider.pos_abs() == veh->abs_part_pos( top ) );
        const auto before = rider.pos_abs();
        veh->precalc_mounts( 1, 90_degrees, point_rel_ms::zero );
        REQUIRE( here.displace_vehicle( *veh, tripoint_rel_ms::east ) );
        veh->face.init( 90_degrees );
        CHECK( rider.pos_abs() != before + tripoint::east );
        CHECK( rider.pos_abs() == veh->abs_part_pos( top ) );
        CHECK( veh->abs_part_pos( top ) == veh->abs_part_pos( bottom ) + tripoint::above );
        std::ostringstream saved;
        JsonOut json( saved );
        veh->serialize( json );
        veh->deserialize( json_loader::from_string( saved.str() ).get_object() );
        here.rebuild_vehicle_level_caches();
        REQUIRE( rider.pos_abs() == veh->abs_part_pos( top ) );
        REQUIRE( veh->get_passenger( veh->boarded_parts().at( 0 ) ) == &rider );
        REQUIRE( g->move_between_vehicle_decks( -1 ) );
        CHECK( rider.pos_abs() == veh->abs_part_pos( bottom ) );
        here.unboard_vehicle( rider.pos_bub( here ) );
    }

    SECTION( "a whole vehicle reloads with both decks" ) {
        std::ostringstream stream;
        JsonOut json( stream );
        veh->serialize( json );
        vehicle loaded( vproto_id( "none" ) );
        loaded.deserialize( json_loader::from_string( stream.str() ).get_object() );
        CHECK( loaded.parts_at_relative( upper, true ).size() == 2 );
        CHECK( loaded.parts_at_relative( lower, true ).size() == 2 );
        CHECK( loaded.abs_part_pos( top ) == loaded.abs_part_pos( bottom ) + tripoint::above );
    }
}
