#include <algorithm>
#include <array>
#include <sstream>
#include <string>

#include "avatar.h"
#include "calendar.h"
#include "cata_catch.h"
#include "flexbuffer_json.h"
#include "game.h"
#include "item.h"
#include "json.h"
#include "json_loader.h"
#include "map_helpers.h"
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

    SECTION( "a wall on the upper level hits the upper frame" ) {
        const auto ahead = tripoint_rel_ms::east;
        const auto wall = veh->bub_part_pos( here, top ) + ahead;
        here.ter_set( wall, ter_id( "t_wall" ) );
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
        here.displace_vehicle( *veh, tripoint_rel_ms::east );
        CHECK( rider.pos_abs() != before );
        CHECK( rider.pos_abs() == veh->abs_part_pos( top ) );
        CHECK( veh->abs_part_pos( top ) == veh->abs_part_pos( bottom ) + tripoint::above );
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
