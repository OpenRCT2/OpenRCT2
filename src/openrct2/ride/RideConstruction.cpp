/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "RideConstruction.h"

#include "../Context.h"
#include "../GameState.h"
#include "../Input.h"
#include "../actions/GameActionRunner.h"
#include "../actions/ResultWithMessage.h"
#include "../actions/ride/RideEntranceExitRemoveAction.h"
#include "../actions/ride/RideSetSettingAction.h"
#include "../actions/ride/RideSetStatusAction.h"
#include "../actions/track/TrackRemoveAction.h"
#include "../entity/EntityList.h"
#include "../entity/EntityRegistry.h"
#include "../entity/Staff.h"
#include "../interface/WidgetIndexGlobals.h"
#include "../interface/WindowBase.h"
#include "../localisation/Formatter.h"
#include "../network/Network.h"
#include "../ride/Station.h"
#include "../ui/WindowManager.h"
#include "../windows/Intent.h"
#include "../world/Entrance.h"
#include "../world/Footpath.h"
#include "../world/Location.hpp"
#include "../world/Map.h"
#include "../world/MapSelection.h"
#include "../world/TileElementsView.h"
#include "../world/tile_element/EntranceElement.h"
#include "../world/tile_element/PathElement.h"
#include "../world/tile_element/TileElement.h"
#include "../world/tile_element/TrackElement.h"
#include "Ride.h"
#include "RideData.h"
#include "TrackData.h"
#include "TrackIteration.h"
#include "TrainManager.h"
#include "Vehicle.h"
#include "ted/TrackElementDescriptor.h"

#include <cassert>
#include <sfl/static_vector.hpp>

namespace OpenRCT2
{
    using namespace OpenRCT2::TrackMetadata;
    using OpenRCT2::GameActions::CommandFlag;
    using OpenRCT2::GameActions::CommandFlags;

    struct TrackDescriptor
    {
        bool startsDiagonally;
        TrackPitch slopeStart;
        TrackRoll rollStart;
        TrackCurve trackCurve;
        TrackPitch slopeEnd;
        TrackRoll rollEnd;
        TrackElemType trackElement;
    };

    // clang-format off
    static constexpr TrackDescriptor kNextSelectedPiece[186] = {
        {   true,   TrackPitch::down60,     TrackRoll::none,    TrackCurve::none,             TrackPitch::down60,   TrackRoll::none,    TrackElemType::diagDown60                              },
        {   true,   TrackPitch::down60,     TrackRoll::none,    TrackCurve::none,             TrackPitch::down25,   TrackRoll::none,    TrackElemType::diagDown60ToDown25                      },
        {   true,   TrackPitch::down60,     TrackRoll::none,    TrackCurve::none,             TrackPitch::none,     TrackRoll::none,    TrackElemType::diagDown60ToFlat                        },
        {   true,   TrackPitch::down25,     TrackRoll::none,    TrackCurve::none,             TrackPitch::down60,   TrackRoll::none,    TrackElemType::diagDown25ToDown60                      },
        {   true,   TrackPitch::down25,     TrackRoll::none,    TrackCurve::none,             TrackPitch::down25,   TrackRoll::none,    TrackElemType::diagDown25                              },
        {   true,   TrackPitch::down25,     TrackRoll::none,    TrackCurve::none,             TrackPitch::none,     TrackRoll::left,    TrackElemType::diagDown25ToLeftBank                    },
        {   true,   TrackPitch::down25,     TrackRoll::none,    TrackCurve::none,             TrackPitch::none,     TrackRoll::none,    TrackElemType::diagDown25ToFlat                        },
        {   true,   TrackPitch::down25,     TrackRoll::none,    TrackCurve::none,             TrackPitch::none,     TrackRoll::right,   TrackElemType::diagDown25ToRightBank                   },
        {   true,   TrackPitch::none,       TrackRoll::left,    TrackCurve::leftLarge,        TrackPitch::none,     TrackRoll::left,    TrackElemType::leftEighthBankToOrthogonal              },
        {   true,   TrackPitch::none,       TrackRoll::left,    TrackCurve::none,             TrackPitch::down25,   TrackRoll::none,    TrackElemType::diagLeftBankToDown25                    },
        {   true,   TrackPitch::none,       TrackRoll::left,    TrackCurve::none,             TrackPitch::none,     TrackRoll::left,    TrackElemType::diagLeftBank                            },
        {   true,   TrackPitch::none,       TrackRoll::left,    TrackCurve::none,             TrackPitch::none,     TrackRoll::none,    TrackElemType::diagLeftBankToFlat                      },
        {   true,   TrackPitch::none,       TrackRoll::left,    TrackCurve::none,             TrackPitch::up25,     TrackRoll::none,    TrackElemType::diagLeftBankToUp25                      },
        {   true,   TrackPitch::none,       TrackRoll::none,    TrackCurve::leftLarge,        TrackPitch::none,     TrackRoll::none,    TrackElemType::leftEighthToOrthogonal                  },
        {   true,   TrackPitch::none,       TrackRoll::none,    TrackCurve::none,             TrackPitch::down60,   TrackRoll::none,    TrackElemType::diagFlatToDown60                        },
        {   true,   TrackPitch::none,       TrackRoll::none,    TrackCurve::none,             TrackPitch::down25,   TrackRoll::none,    TrackElemType::diagFlatToDown25                        },
        {   true,   TrackPitch::none,       TrackRoll::none,    TrackCurve::none,             TrackPitch::none,     TrackRoll::left,    TrackElemType::diagFlatToLeftBank                      },
        {   true,   TrackPitch::none,       TrackRoll::none,    TrackCurve::none,             TrackPitch::none,     TrackRoll::none,    TrackElemType::diagFlat                                },
        {   true,   TrackPitch::none,       TrackRoll::none,    TrackCurve::none,             TrackPitch::none,     TrackRoll::right,   TrackElemType::diagFlatToRightBank                     },
        {   true,   TrackPitch::none,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up25,     TrackRoll::none,    TrackElemType::diagFlatToUp25                          },
        {   true,   TrackPitch::none,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up60,     TrackRoll::none,    TrackElemType::diagFlatToUp60                          },
        {   true,   TrackPitch::none,       TrackRoll::none,    TrackCurve::rightLarge,       TrackPitch::none,     TrackRoll::none,    TrackElemType::rightEighthToOrthogonal                 },
        {   true,   TrackPitch::none,       TrackRoll::right,   TrackCurve::none,             TrackPitch::down25,   TrackRoll::none,    TrackElemType::diagRightBankToDown25                   },
        {   true,   TrackPitch::none,       TrackRoll::right,   TrackCurve::none,             TrackPitch::none,     TrackRoll::none,    TrackElemType::diagRightBankToFlat                     },
        {   true,   TrackPitch::none,       TrackRoll::right,   TrackCurve::none,             TrackPitch::none,     TrackRoll::right,   TrackElemType::diagRightBank                           },
        {   true,   TrackPitch::none,       TrackRoll::right,   TrackCurve::none,             TrackPitch::up25,     TrackRoll::none,    TrackElemType::diagRightBankToUp25                     },
        {   true,   TrackPitch::none,       TrackRoll::right,   TrackCurve::rightLarge,       TrackPitch::none,     TrackRoll::right,   TrackElemType::rightEighthBankToOrthogonal             },
        {   true,   TrackPitch::up25,       TrackRoll::none,    TrackCurve::none,             TrackPitch::none,     TrackRoll::left,    TrackElemType::diagUp25ToLeftBank                      },
        {   true,   TrackPitch::up25,       TrackRoll::none,    TrackCurve::none,             TrackPitch::none,     TrackRoll::none,    TrackElemType::diagUp25ToFlat                          },
        {   true,   TrackPitch::up25,       TrackRoll::none,    TrackCurve::none,             TrackPitch::none,     TrackRoll::right,   TrackElemType::diagUp25ToRightBank                     },
        {   true,   TrackPitch::up25,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up25,     TrackRoll::none,    TrackElemType::diagUp25                                },
        {   true,   TrackPitch::up25,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up60,     TrackRoll::none,    TrackElemType::diagUp25ToUp60                          },
        {   true,   TrackPitch::up60,       TrackRoll::none,    TrackCurve::none,             TrackPitch::none,     TrackRoll::none,    TrackElemType::diagUp60ToFlat                          },
        {   true,   TrackPitch::up60,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up25,     TrackRoll::none,    TrackElemType::diagUp60ToUp25                          },
        {   true,   TrackPitch::up60,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up60,     TrackRoll::none,    TrackElemType::diagUp60                                },
        {   false,  TrackPitch::down90,     TrackRoll::none,    TrackCurve::leftSmall,        TrackPitch::down90,   TrackRoll::none,    TrackElemType::leftQuarterTurn1TileDown90              },
        {   false,  TrackPitch::down90,     TrackRoll::none,    TrackCurve::none,             TrackPitch::down90,   TrackRoll::none,    TrackElemType::down90                                  },
        {   false,  TrackPitch::down90,     TrackRoll::none,    TrackCurve::none,             TrackPitch::down60,   TrackRoll::none,    TrackElemType::down90ToDown60                          },
        {   false,  TrackPitch::down90,     TrackRoll::none,    TrackCurve::rightSmall,       TrackPitch::down90,   TrackRoll::none,    TrackElemType::rightQuarterTurn1TileDown90             },
        {   false,  TrackPitch::down60,     TrackRoll::none,    TrackCurve::leftSmall,        TrackPitch::down60,   TrackRoll::none,    TrackElemType::leftQuarterTurn1TileDown60              },
        {   false,  TrackPitch::down60,     TrackRoll::none,    TrackCurve::none,             TrackPitch::down90,   TrackRoll::none,    TrackElemType::down60ToDown90                          },
        {   false,  TrackPitch::down60,     TrackRoll::none,    TrackCurve::none,             TrackPitch::down60,   TrackRoll::none,    TrackElemType::down60                                  },
        {   false,  TrackPitch::down60,     TrackRoll::none,    TrackCurve::none,             TrackPitch::down25,   TrackRoll::none,    TrackElemType::down60ToDown25                          },
        {   false,  TrackPitch::down60,     TrackRoll::none,    TrackCurve::none,             TrackPitch::none,     TrackRoll::none,    TrackElemType::down60ToFlat                            },
        {   false,  TrackPitch::down60,     TrackRoll::none,    TrackCurve::rightSmall,       TrackPitch::down60,   TrackRoll::none,    TrackElemType::rightQuarterTurn1TileDown60             },
        {   false,  TrackPitch::down25,     TrackRoll::left,    TrackCurve::leftSmall,        TrackPitch::down25,   TrackRoll::left,    TrackElemType::leftBankedQuarterTurn3TileDown25        },
        {   false,  TrackPitch::down25,     TrackRoll::left,    TrackCurve::left,             TrackPitch::down25,   TrackRoll::left,    TrackElemType::leftBankedQuarterTurn5TileDown25        },
        {   false,  TrackPitch::down25,     TrackRoll::left,    TrackCurve::none,             TrackPitch::down25,   TrackRoll::left,    TrackElemType::down25LeftBanked                        },
        {   false,  TrackPitch::down25,     TrackRoll::left,    TrackCurve::none,             TrackPitch::down25,   TrackRoll::none,    TrackElemType::leftBankedDown25ToDown25                },
        {   false,  TrackPitch::down25,     TrackRoll::left,    TrackCurve::none,             TrackPitch::none,     TrackRoll::left,    TrackElemType::leftBankedDown25ToLeftBankedFlat        },
        {   false,  TrackPitch::down25,     TrackRoll::left,    TrackCurve::none,             TrackPitch::none,     TrackRoll::none,    TrackElemType::leftBankedDown25ToFlat                  },
        {   false,  TrackPitch::down25,     TrackRoll::none,    TrackCurve::leftSmall,        TrackPitch::down25,   TrackRoll::none,    TrackElemType::leftQuarterTurn3TilesDown25             },
        {   false,  TrackPitch::down25,     TrackRoll::none,    TrackCurve::leftSmall,        TrackPitch::none,     TrackRoll::left,    TrackElemType::leftQuarterTurn3TilesDown25ToLeftBank   },
        {   false,  TrackPitch::down25,     TrackRoll::none,    TrackCurve::left,             TrackPitch::down25,   TrackRoll::none,    TrackElemType::leftQuarterTurn5TilesDown25             },
        {   false,  TrackPitch::down25,     TrackRoll::none,    TrackCurve::none,             TrackPitch::down60,   TrackRoll::none,    TrackElemType::down25ToDown60                          },
        {   false,  TrackPitch::down25,     TrackRoll::none,    TrackCurve::none,             TrackPitch::down25,   TrackRoll::left,    TrackElemType::down25ToLeftBankedDown25                },
        {   false,  TrackPitch::down25,     TrackRoll::none,    TrackCurve::none,             TrackPitch::down25,   TrackRoll::none,    TrackElemType::down25                                  },
        {   false,  TrackPitch::down25,     TrackRoll::none,    TrackCurve::none,             TrackPitch::down25,   TrackRoll::right,   TrackElemType::down25ToRightBankedDown25               },
        {   false,  TrackPitch::down25,     TrackRoll::none,    TrackCurve::none,             TrackPitch::none,     TrackRoll::left,    TrackElemType::down25ToLeftBank                        },
        {   false,  TrackPitch::down25,     TrackRoll::none,    TrackCurve::none,             TrackPitch::none,     TrackRoll::none,    TrackElemType::down25ToFlat                            },
        {   false,  TrackPitch::down25,     TrackRoll::none,    TrackCurve::none,             TrackPitch::none,     TrackRoll::right,   TrackElemType::down25ToRightBank                       },
        {   false,  TrackPitch::down25,     TrackRoll::none,    TrackCurve::right,            TrackPitch::down25,   TrackRoll::none,    TrackElemType::rightQuarterTurn5TilesDown25            },
        {   false,  TrackPitch::down25,     TrackRoll::none,    TrackCurve::rightSmall,       TrackPitch::none,     TrackRoll::right,   TrackElemType::rightQuarterTurn3TilesDown25ToRightBank },
        {   false,  TrackPitch::down25,     TrackRoll::none,    TrackCurve::rightSmall,       TrackPitch::down25,   TrackRoll::none,    TrackElemType::rightQuarterTurn3TilesDown25            },
        {   false,  TrackPitch::down25,     TrackRoll::right,   TrackCurve::none,             TrackPitch::down25,   TrackRoll::none,    TrackElemType::rightBankedDown25ToDown25               },
        {   false,  TrackPitch::down25,     TrackRoll::right,   TrackCurve::none,             TrackPitch::down25,   TrackRoll::right,   TrackElemType::down25RightBanked                       },
        {   false,  TrackPitch::down25,     TrackRoll::right,   TrackCurve::none,             TrackPitch::none,     TrackRoll::none,    TrackElemType::rightBankedDown25ToFlat                 },
        {   false,  TrackPitch::down25,     TrackRoll::right,   TrackCurve::none,             TrackPitch::none,     TrackRoll::right,   TrackElemType::rightBankedDown25ToRightBankedFlat      },
        {   false,  TrackPitch::down25,     TrackRoll::right,   TrackCurve::right,            TrackPitch::down25,   TrackRoll::right,   TrackElemType::rightBankedQuarterTurn5TileDown25       },
        {   false,  TrackPitch::down25,     TrackRoll::right,   TrackCurve::rightSmall,       TrackPitch::down25,   TrackRoll::right,   TrackElemType::rightBankedQuarterTurn3TileDown25       },
        {   false,  TrackPitch::none,       TrackRoll::left,    TrackCurve::leftSmall,        TrackPitch::none,     TrackRoll::left,    TrackElemType::leftBankedQuarterTurn3Tiles             },
        {   false,  TrackPitch::none,       TrackRoll::left,    TrackCurve::leftSmall,        TrackPitch::up25,     TrackRoll::none,    TrackElemType::leftBankToLeftQuarterTurn3TilesUp25     },
        {   false,  TrackPitch::none,       TrackRoll::left,    TrackCurve::left,             TrackPitch::none,     TrackRoll::left,    TrackElemType::bankedLeftQuarterTurn5Tiles             },
        {   false,  TrackPitch::none,       TrackRoll::left,    TrackCurve::leftLarge,        TrackPitch::none,     TrackRoll::left,    TrackElemType::leftEighthBankToDiag                    },
        {   false,  TrackPitch::none,       TrackRoll::left,    TrackCurve::none,             TrackPitch::down25,   TrackRoll::left,    TrackElemType::leftBankedFlatToLeftBankedDown25        },
        {   false,  TrackPitch::none,       TrackRoll::left,    TrackCurve::none,             TrackPitch::down25,   TrackRoll::none,    TrackElemType::leftBankToDown25                        },
        {   false,  TrackPitch::none,       TrackRoll::left,    TrackCurve::none,             TrackPitch::none,     TrackRoll::left,    TrackElemType::leftBank                                },
        {   false,  TrackPitch::none,       TrackRoll::left,    TrackCurve::none,             TrackPitch::none,     TrackRoll::none,    TrackElemType::leftBankToFlat                          },
        {   false,  TrackPitch::none,       TrackRoll::left,    TrackCurve::none,             TrackPitch::up25,     TrackRoll::left,    TrackElemType::leftBankedFlatToLeftBankedUp25          },
        {   false,  TrackPitch::none,       TrackRoll::left,    TrackCurve::none,             TrackPitch::up25,     TrackRoll::none,    TrackElemType::leftBankToUp25                          },
        {   false,  TrackPitch::none,       TrackRoll::none,    TrackCurve::leftSmall,        TrackPitch::none,     TrackRoll::none,    TrackElemType::leftQuarterTurn3Tiles                   },
        {   false,  TrackPitch::none,       TrackRoll::none,    TrackCurve::left,             TrackPitch::none,     TrackRoll::none,    TrackElemType::leftQuarterTurn5Tiles                   },
        {   false,  TrackPitch::none,       TrackRoll::none,    TrackCurve::leftLarge,        TrackPitch::none,     TrackRoll::none,    TrackElemType::leftEighthToDiag                        },
        {   false,  TrackPitch::none,       TrackRoll::none,    TrackCurve::none,             TrackPitch::down60,   TrackRoll::none,    TrackElemType::flatToDown60                            },
        {   false,  TrackPitch::none,       TrackRoll::none,    TrackCurve::none,             TrackPitch::down25,   TrackRoll::left,    TrackElemType::flatToLeftBankedDown25                  },
        {   false,  TrackPitch::none,       TrackRoll::none,    TrackCurve::none,             TrackPitch::down25,   TrackRoll::none,    TrackElemType::flatToDown25                            },
        {   false,  TrackPitch::none,       TrackRoll::none,    TrackCurve::none,             TrackPitch::down25,   TrackRoll::right,   TrackElemType::flatToRightBankedDown25                 },
        {   false,  TrackPitch::none,       TrackRoll::none,    TrackCurve::none,             TrackPitch::none,     TrackRoll::left,    TrackElemType::flatToLeftBank                          },
        {   false,  TrackPitch::none,       TrackRoll::none,    TrackCurve::none,             TrackPitch::none,     TrackRoll::none,    TrackElemType::flat                                    },
        {   false,  TrackPitch::none,       TrackRoll::none,    TrackCurve::leftVerySmall,    TrackPitch::none,     TrackRoll::none,    TrackElemType::leftQuarterTurn1Tile                    },
        {   false,  TrackPitch::none,       TrackRoll::none,    TrackCurve::rightVerySmall,   TrackPitch::none,     TrackRoll::none,    TrackElemType::rightQuarterTurn1Tile                   },
        {   false,  TrackPitch::none,       TrackRoll::none,    TrackCurve::none,             TrackPitch::none,     TrackRoll::right,   TrackElemType::flatToRightBank                         },
        {   false,  TrackPitch::none,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up25,     TrackRoll::left,    TrackElemType::flatToLeftBankedUp25                    },
        {   false,  TrackPitch::none,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up25,     TrackRoll::none,    TrackElemType::flatToUp25                              },
        {   false,  TrackPitch::none,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up25,     TrackRoll::right,   TrackElemType::flatToRightBankedUp25                   },
        {   false,  TrackPitch::none,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up60,     TrackRoll::none,    TrackElemType::flatToUp60                              },
        {   false,  TrackPitch::none,       TrackRoll::none,    TrackCurve::rightLarge,       TrackPitch::none,     TrackRoll::none,    TrackElemType::rightEighthToDiag                       },
        {   false,  TrackPitch::none,       TrackRoll::none,    TrackCurve::right,            TrackPitch::none,     TrackRoll::none,    TrackElemType::rightQuarterTurn5Tiles                  },
        {   false,  TrackPitch::none,       TrackRoll::none,    TrackCurve::rightSmall,       TrackPitch::none,     TrackRoll::none,    TrackElemType::rightQuarterTurn3Tiles                  },
        {   false,  TrackPitch::none,       TrackRoll::right,   TrackCurve::none,             TrackPitch::down25,   TrackRoll::none,    TrackElemType::rightBankToDown25                       },
        {   false,  TrackPitch::none,       TrackRoll::right,   TrackCurve::none,             TrackPitch::down25,   TrackRoll::right,   TrackElemType::rightBankedFlatToRightBankedDown25      },
        {   false,  TrackPitch::none,       TrackRoll::right,   TrackCurve::none,             TrackPitch::none,     TrackRoll::none,    TrackElemType::rightBankToFlat                         },
        {   false,  TrackPitch::none,       TrackRoll::right,   TrackCurve::none,             TrackPitch::none,     TrackRoll::right,   TrackElemType::rightBank                               },
        {   false,  TrackPitch::none,       TrackRoll::right,   TrackCurve::none,             TrackPitch::up25,     TrackRoll::none,    TrackElemType::rightBankToUp25                         },
        {   false,  TrackPitch::none,       TrackRoll::right,   TrackCurve::none,             TrackPitch::up25,     TrackRoll::right,   TrackElemType::rightBankedFlatToRightBankedUp25        },
        {   false,  TrackPitch::none,       TrackRoll::right,   TrackCurve::rightLarge,       TrackPitch::none,     TrackRoll::right,   TrackElemType::rightEighthBankToDiag                   },
        {   false,  TrackPitch::none,       TrackRoll::right,   TrackCurve::right,            TrackPitch::none,     TrackRoll::right,   TrackElemType::bankedRightQuarterTurn5Tiles            },
        {   false,  TrackPitch::none,       TrackRoll::right,   TrackCurve::rightSmall,       TrackPitch::none,     TrackRoll::right,   TrackElemType::rightBankedQuarterTurn3Tiles            },
        {   false,  TrackPitch::none,       TrackRoll::right,   TrackCurve::rightSmall,       TrackPitch::up25,     TrackRoll::none,    TrackElemType::rightBankToRightQuarterTurn3TilesUp25   },
        {   false,  TrackPitch::up25,       TrackRoll::left,    TrackCurve::leftSmall,        TrackPitch::up25,     TrackRoll::left,    TrackElemType::leftBankedQuarterTurn3TileUp25          },
        {   false,  TrackPitch::up25,       TrackRoll::left,    TrackCurve::left,             TrackPitch::up25,     TrackRoll::left,    TrackElemType::leftBankedQuarterTurn5TileUp25          },
        {   false,  TrackPitch::up25,       TrackRoll::left,    TrackCurve::none,             TrackPitch::none,     TrackRoll::left,    TrackElemType::leftBankedUp25ToLeftBankedFlat          },
        {   false,  TrackPitch::up25,       TrackRoll::left,    TrackCurve::none,             TrackPitch::none,     TrackRoll::none,    TrackElemType::leftBankedUp25ToFlat                    },
        {   false,  TrackPitch::up25,       TrackRoll::left,    TrackCurve::none,             TrackPitch::up25,     TrackRoll::left,    TrackElemType::up25LeftBanked                          },
        {   false,  TrackPitch::up25,       TrackRoll::left,    TrackCurve::none,             TrackPitch::up25,     TrackRoll::none,    TrackElemType::leftBankedUp25ToUp25                    },
        {   false,  TrackPitch::up25,       TrackRoll::none,    TrackCurve::leftSmall,        TrackPitch::up25,     TrackRoll::none,    TrackElemType::leftQuarterTurn3TilesUp25               },
        {   false,  TrackPitch::up25,       TrackRoll::none,    TrackCurve::left,             TrackPitch::up25,     TrackRoll::none,    TrackElemType::leftQuarterTurn5TilesUp25               },
        {   false,  TrackPitch::up25,       TrackRoll::none,    TrackCurve::none,             TrackPitch::none,     TrackRoll::left,    TrackElemType::up25ToLeftBank                          },
        {   false,  TrackPitch::up25,       TrackRoll::none,    TrackCurve::none,             TrackPitch::none,     TrackRoll::none,    TrackElemType::up25ToFlat                              },
        {   false,  TrackPitch::up25,       TrackRoll::none,    TrackCurve::none,             TrackPitch::none,     TrackRoll::right,   TrackElemType::up25ToRightBank                         },
        {   false,  TrackPitch::up25,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up25,     TrackRoll::left,    TrackElemType::up25ToLeftBankedUp25                    },
        {   false,  TrackPitch::up25,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up25,     TrackRoll::none,    TrackElemType::up25                                    },
        {   false,  TrackPitch::up25,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up25,     TrackRoll::right,   TrackElemType::up25ToRightBankedUp25                   },
        {   false,  TrackPitch::up25,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up60,     TrackRoll::none,    TrackElemType::up25ToUp60                              },
        {   false,  TrackPitch::up25,       TrackRoll::none,    TrackCurve::right,            TrackPitch::up25,     TrackRoll::none,    TrackElemType::rightQuarterTurn5TilesUp25              },
        {   false,  TrackPitch::up25,       TrackRoll::none,    TrackCurve::rightSmall,       TrackPitch::up25,     TrackRoll::none,    TrackElemType::rightQuarterTurn3TilesUp25              },
        {   false,  TrackPitch::up25,       TrackRoll::right,   TrackCurve::none,             TrackPitch::none,     TrackRoll::none,    TrackElemType::rightBankedUp25ToFlat                   },
        {   false,  TrackPitch::up25,       TrackRoll::right,   TrackCurve::none,             TrackPitch::none,     TrackRoll::right,   TrackElemType::rightBankedUp25ToRightBankedFlat        },
        {   false,  TrackPitch::up25,       TrackRoll::right,   TrackCurve::none,             TrackPitch::up25,     TrackRoll::none,    TrackElemType::rightBankedUp25ToUp25                   },
        {   false,  TrackPitch::up25,       TrackRoll::right,   TrackCurve::none,             TrackPitch::up25,     TrackRoll::right,   TrackElemType::up25RightBanked                         },
        {   false,  TrackPitch::up25,       TrackRoll::right,   TrackCurve::right,            TrackPitch::up25,     TrackRoll::right,   TrackElemType::rightBankedQuarterTurn5TileUp25         },
        {   false,  TrackPitch::up25,       TrackRoll::right,   TrackCurve::rightSmall,       TrackPitch::up25,     TrackRoll::right,   TrackElemType::rightBankedQuarterTurn3TileUp25         },
        {   false,  TrackPitch::up60,       TrackRoll::none,    TrackCurve::leftSmall,        TrackPitch::up60,     TrackRoll::none,    TrackElemType::leftQuarterTurn1TileUp60                },
        {   false,  TrackPitch::up60,       TrackRoll::none,    TrackCurve::none,             TrackPitch::none,     TrackRoll::none,    TrackElemType::up60ToFlat                              },
        {   false,  TrackPitch::up60,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up25,     TrackRoll::none,    TrackElemType::up60ToUp25                              },
        {   false,  TrackPitch::up60,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up60,     TrackRoll::none,    TrackElemType::up60                                    },
        {   false,  TrackPitch::up60,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up90,     TrackRoll::none,    TrackElemType::up60ToUp90                              },
        {   false,  TrackPitch::up60,       TrackRoll::none,    TrackCurve::rightSmall,       TrackPitch::up60,     TrackRoll::none,    TrackElemType::rightQuarterTurn1TileUp60               },
        {   false,  TrackPitch::up90,       TrackRoll::none,    TrackCurve::leftSmall,        TrackPitch::up90,     TrackRoll::none,    TrackElemType::leftQuarterTurn1TileUp90                },
        {   false,  TrackPitch::up90,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up60,     TrackRoll::none,    TrackElemType::up90ToUp60                              },
        {   false,  TrackPitch::up90,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up90,     TrackRoll::none,    TrackElemType::up90                                    },
        {   false,  TrackPitch::up90,       TrackRoll::none,    TrackCurve::rightSmall,       TrackPitch::up90,     TrackRoll::none,    TrackElemType::rightQuarterTurn1TileUp90               },
        {   false,  TrackPitch::up25,       TrackRoll::none,    TrackCurve::leftLarge,        TrackPitch::up25,     TrackRoll::none,    TrackElemType::leftEighthToDiagUp25                    },
        {   false,  TrackPitch::up25,       TrackRoll::none,    TrackCurve::rightLarge,       TrackPitch::up25,     TrackRoll::none,    TrackElemType::rightEighthToDiagUp25                   },
        {   false,  TrackPitch::down25,     TrackRoll::none,    TrackCurve::leftLarge,        TrackPitch::down25,   TrackRoll::none,    TrackElemType::leftEighthToDiagDown25                  },
        {   false,  TrackPitch::down25,     TrackRoll::none,    TrackCurve::rightLarge,       TrackPitch::down25,   TrackRoll::none,    TrackElemType::rightEighthToDiagDown25                 },
        {   true,   TrackPitch::up25,       TrackRoll::none,    TrackCurve::leftLarge,        TrackPitch::up25,     TrackRoll::none,    TrackElemType::leftEighthToOrthogonalUp25              },
        {   true,   TrackPitch::up25,       TrackRoll::none,    TrackCurve::rightLarge,       TrackPitch::up25,     TrackRoll::none,    TrackElemType::rightEighthToOrthogonalUp25             },
        {   true,   TrackPitch::down25,     TrackRoll::none,    TrackCurve::leftLarge,        TrackPitch::down25,   TrackRoll::none,    TrackElemType::leftEighthToOrthogonalDown25            },
        {   true,   TrackPitch::down25,     TrackRoll::none,    TrackCurve::rightLarge,       TrackPitch::down25,   TrackRoll::none,    TrackElemType::rightEighthToOrthogonalDown25           },
        {   true,   TrackPitch::up25,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up25,     TrackRoll::left,    TrackElemType::diagUp25ToLeftBankedUp25                },
        {   true,   TrackPitch::up25,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up25,     TrackRoll::right,   TrackElemType::diagUp25ToRightBankedUp25               },
        {   true,   TrackPitch::up25,       TrackRoll::left,    TrackCurve::none,             TrackPitch::up25,     TrackRoll::none,    TrackElemType::diagLeftBankedUp25ToUp25                },
        {   true,   TrackPitch::up25,       TrackRoll::right,   TrackCurve::none,             TrackPitch::up25,     TrackRoll::none,    TrackElemType::diagRightBankedUp25ToUp25               },
        {   true,   TrackPitch::down25,     TrackRoll::none,    TrackCurve::none,             TrackPitch::down25,   TrackRoll::left,    TrackElemType::diagDown25ToLeftBankedDown25            },
        {   true,   TrackPitch::down25,     TrackRoll::none,    TrackCurve::none,             TrackPitch::down25,   TrackRoll::right,   TrackElemType::diagDown25ToRightBankedDown25           },
        {   true,   TrackPitch::down25,     TrackRoll::left,    TrackCurve::none,             TrackPitch::down25,   TrackRoll::none,    TrackElemType::diagLeftBankedDown25ToDown25            },
        {   true,   TrackPitch::down25,     TrackRoll::right,   TrackCurve::none,             TrackPitch::down25,   TrackRoll::none,    TrackElemType::diagRightBankedDown25ToDown25           },
        {   true,   TrackPitch::none,       TrackRoll::left,    TrackCurve::none,             TrackPitch::up25,     TrackRoll::left,    TrackElemType::diagLeftBankedFlatToLeftBankedUp25      },
        {   true,   TrackPitch::none,       TrackRoll::right,   TrackCurve::none,             TrackPitch::up25,     TrackRoll::right,   TrackElemType::diagRightBankedFlatToRightBankedUp25    },
        {   true,   TrackPitch::up25,       TrackRoll::left,    TrackCurve::none,             TrackPitch::none,     TrackRoll::left,    TrackElemType::diagLeftBankedUp25ToLeftBankedFlat      },
        {   true,   TrackPitch::up25,       TrackRoll::right,   TrackCurve::none,             TrackPitch::none,     TrackRoll::right,   TrackElemType::diagRightBankedUp25ToRightBankedFlat    },
        {   true,   TrackPitch::none,       TrackRoll::left,    TrackCurve::none,             TrackPitch::down25,   TrackRoll::left,    TrackElemType::diagLeftBankedFlatToLeftBankedDown25    },
        {   true,   TrackPitch::none,       TrackRoll::right,   TrackCurve::none,             TrackPitch::down25,   TrackRoll::right,   TrackElemType::diagRightBankedFlatToRightBankedDown25  },
        {   true,   TrackPitch::down25,     TrackRoll::left,    TrackCurve::none,             TrackPitch::none,     TrackRoll::left,    TrackElemType::diagLeftBankedDown25ToLeftBankedFlat    },
        {   true,   TrackPitch::down25,     TrackRoll::right,   TrackCurve::none,             TrackPitch::none,     TrackRoll::right,   TrackElemType::diagRightBankedDown25ToRightBankedFlat  },
        {   true,   TrackPitch::none,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up25,     TrackRoll::left,    TrackElemType::diagFlatToLeftBankedUp25                },
        {   true,   TrackPitch::none,       TrackRoll::none,    TrackCurve::none,             TrackPitch::up25,     TrackRoll::right,   TrackElemType::diagFlatToRightBankedUp25               },
        {   true,   TrackPitch::up25,       TrackRoll::left,    TrackCurve::none,             TrackPitch::none,     TrackRoll::none,    TrackElemType::diagLeftBankedUp25ToFlat                },
        {   true,   TrackPitch::up25,       TrackRoll::right,   TrackCurve::none,             TrackPitch::none,     TrackRoll::none,    TrackElemType::diagRightBankedUp25ToFlat               },
        {   true,   TrackPitch::none,       TrackRoll::none,    TrackCurve::none,             TrackPitch::down25,   TrackRoll::left,    TrackElemType::diagFlatToLeftBankedDown25              },
        {   true,   TrackPitch::none,       TrackRoll::none,    TrackCurve::none,             TrackPitch::down25,   TrackRoll::right,   TrackElemType::diagFlatToRightBankedDown25             },
        {   true,   TrackPitch::down25,     TrackRoll::left,    TrackCurve::none,             TrackPitch::none,     TrackRoll::none,    TrackElemType::diagLeftBankedDown25ToFlat              },
        {   true,   TrackPitch::down25,     TrackRoll::right,   TrackCurve::none,             TrackPitch::none,     TrackRoll::none,    TrackElemType::diagRightBankedDown25ToFlat             },
        {   true,   TrackPitch::up25,       TrackRoll::left,    TrackCurve::none,             TrackPitch::up25,     TrackRoll::left,    TrackElemType::diagUp25LeftBanked                      },
        {   true,   TrackPitch::up25,       TrackRoll::right,   TrackCurve::none,             TrackPitch::up25,     TrackRoll::right,   TrackElemType::diagUp25RightBanked                     },
        {   true,   TrackPitch::down25,     TrackRoll::left,    TrackCurve::none,             TrackPitch::down25,   TrackRoll::left,    TrackElemType::diagDown25LeftBanked                    },
        {   true,   TrackPitch::down25,     TrackRoll::right,   TrackCurve::none,             TrackPitch::down25,   TrackRoll::right,   TrackElemType::diagDown25RightBanked                   },
        {   false,  TrackPitch::up25,       TrackRoll::left,    TrackCurve::leftLarge,        TrackPitch::up25,     TrackRoll::left,    TrackElemType::leftEighthBankToDiagUp25                },
        {   false,  TrackPitch::up25,       TrackRoll::right,   TrackCurve::rightLarge,       TrackPitch::up25,     TrackRoll::right,   TrackElemType::rightEighthBankToDiagUp25               },
        {   false,  TrackPitch::down25,     TrackRoll::left,    TrackCurve::leftLarge,        TrackPitch::down25,   TrackRoll::left,    TrackElemType::leftEighthBankToDiagDown25              },
        {   false,  TrackPitch::down25,     TrackRoll::right,   TrackCurve::rightLarge,       TrackPitch::down25,   TrackRoll::right,   TrackElemType::rightEighthBankToDiagDown25             },
        {   true,   TrackPitch::up25,       TrackRoll::left,    TrackCurve::leftLarge,        TrackPitch::up25,     TrackRoll::left,    TrackElemType::leftEighthBankToOrthogonalUp25          },
        {   true,   TrackPitch::up25,       TrackRoll::right,   TrackCurve::rightLarge,       TrackPitch::up25,     TrackRoll::right,   TrackElemType::rightEighthBankToOrthogonalUp25         },
        {   true,   TrackPitch::down25,     TrackRoll::left,    TrackCurve::leftLarge,        TrackPitch::down25,   TrackRoll::left,    TrackElemType::leftEighthBankToOrthogonalDown25        },
        {   true,   TrackPitch::down25,     TrackRoll::right,   TrackCurve::rightLarge,       TrackPitch::down25,   TrackRoll::right,   TrackElemType::rightEighthBankToOrthogonalDown25       },
    };
    // clang-format on

    money64 _currentTrackPrice;

    TypeOrCurve _currentlySelectedTrack{};
    RideConstructionState _rideConstructionState;
    RideId _currentRideIndex;

    CoordsXYZ _currentTrackBegin;

    uint8_t _currentTrackPieceDirection;
    TrackElemType _currentTrackPieceType;
    TrackSelectionFlags _currentTrackSelectionFlags;
    uint32_t _rideConstructionNextArrowPulse = 0;
    TrackPitch _currentTrackPitchEnd;
    TrackRoll _currentTrackRollEnd;
    bool _currentTrackHasLiftHill;
    SelectedAlternative _currentTrackAlternative{};
    TrackElemType _selectedTrackType;

    TrackRoll _previousTrackRollEnd;
    TrackPitch _previousTrackPitchEnd;

    CoordsXYZ _previousTrackPiece;

    uint8_t _currentBrakeSpeed;
    RideColourScheme _currentColourScheme;
    uint8_t _currentSeatRotationAngle;

    CoordsXYZD _unkF440C5;

    EntranceType gRideEntranceExitPlaceType;
    RideId gRideEntranceExitPlaceRideIndex;
    StationIndex gRideEntranceExitPlaceStationIndex;
    RideConstructionState gRideEntranceExitPlacePreviousRideConstructionState;
    Direction gRideEntranceExitPlaceDirection;

    using namespace OpenRCT2::TrackMetadata;

    static int32_t ride_check_if_construction_allowed(Ride& ride)
    {
        Formatter ft;
        const auto* rideEntry = ride.getRideEntry();
        if (rideEntry == nullptr)
        {
            ContextShowError(STR_INVALID_RIDE_TYPE, STR_CANT_EDIT_INVALID_RIDE_TYPE, ft);
            return 0;
        }
        if (ride.flags.has(RideFlag::brokenDown))
        {
            ride.formatNameTo(ft);
            ContextShowError(STR_CANT_START_CONSTRUCTION_ON, STR_HAS_BROKEN_DOWN_AND_REQUIRES_FIXING, ft);
            return 0;
        }

        if (ride.status != RideStatus::closed && ride.status != RideStatus::simulating)
        {
            ride.formatNameTo(ft);
            ContextShowError(STR_CANT_START_CONSTRUCTION_ON, STR_MUST_BE_CLOSED_FIRST, ft);
            return 0;
        }

        return 1;
    }

    static WindowBase* ride_create_or_find_construction_window(RideId rideIndex)
    {
        auto* windowManager = Ui::GetWindowManager();
        auto intent = Intent(INTENT_ACTION_RIDE_CONSTRUCTION_FOCUS);
        intent.PutExtra(INTENT_EXTRA_RIDE_ID, rideIndex.ToUnderlying());
        windowManager->BroadcastIntent(intent);
        return windowManager->FindByClass(WindowClass::rideConstruction);
    }

    /**
     *
     *  rct2: 0x006B4857
     */
    void RideConstructionStart(Ride& ride)
    {
        CoordsXYE trackElement;
        if (RideTryGetOriginElement(ride, &trackElement))
        {
            findTrackGap(ride, trackElement, &trackElement);

            WindowBase* w = WindowGetMain();
            if (w != nullptr && RideModify(trackElement))
                WindowScrollToLocation(*w, { trackElement, trackElement.element->getBaseZ() });
        }
        else
        {
            RideInitialiseConstructionWindow(ride);
        }
    }

    /**
     *
     *  rct2: 0x006DD4D5
     */
    static void ride_remove_cable_lift(Ride& ride)
    {
        if (ride.flags.has(RideFlag::cableLift))
        {
            ride.flags.unset(RideFlag::cableLift);
            auto spriteIndex = ride.cableLift;
            do
            {
                Vehicle* vehicle = getGameState().entities.getEntity<Vehicle>(spriteIndex);
                if (vehicle == nullptr)
                {
                    return;
                }
                vehicle->invalidate();
                spriteIndex = vehicle->next_vehicle_on_train;
                getGameState().entities.entityRemove(vehicle);
            } while (!spriteIndex.IsNull());
        }
    }

    /**
     *
     *  rct2: 0x006DD506
     */
    void Ride::removeVehicles()
    {
        if (flags.has(RideFlag::onTrack))
        {
            flags.unset(RideFlag::onTrack, RideFlag::testInProgress, RideFlag::hasStalledVehicle);

            for (size_t i = 0; i <= Limits::kMaxTrainsPerRide; i++)
            {
                auto spriteIndex = vehicles[i];
                while (!spriteIndex.IsNull())
                {
                    Vehicle* vehicle = getGameState().entities.getEntity<Vehicle>(spriteIndex);
                    if (vehicle == nullptr)
                    {
                        break;
                    }
                    vehicle->invalidate();
                    spriteIndex = vehicle->next_vehicle_on_train;
                    getGameState().entities.entityRemove(vehicle);
                }

                vehicles[i] = EntityId::GetNull();
            }

            for (size_t i = 0; i < Limits::kMaxStationsPerRide; i++)
                stations[i].trainAtStation = RideStation::kNoTrain;

            // Also clean up orphaned vehicles for good measure.
            for (auto* vehicle : TrainManager::View())
            {
                if (vehicle->ride == id)
                {
                    vehicle->invalidate();
                    getGameState().entities.entityRemove(vehicle);
                }
            }
        }
    }

    /**
     *
     *  rct2: 0x006DD4AC
     */
    void RideClearForConstruction(Ride& ride)
    {
        ride.measurement = {};

        ride.flags.unset(RideFlag::breakdownPending, RideFlag::brokenDown);
        ride.windowInvalidateFlags.set(RideInvalidateFlag::main, RideInvalidateFlag::list);

        // Open circuit rides will go directly into building mode (creating ghosts) where it would normally clear the stats,
        // however this causes desyncs since it's directly run from the window and other clients would not get it.
        // To prevent these problems, unconditionally invalidate the test results on all clients in multiplayer games.
        if (Network::GetMode() != Network::Mode::none)
        {
            InvalidateTestResults(ride);
        }

        ride_remove_cable_lift(ride);
        ride.removeVehicles();
        RideClearBlockedTiles(ride);

        // Force close simulating rides, to reset flag widget in Construction UI
        if (ride.status == RideStatus::simulating)
        {
            ride.status = RideStatus::closed;
        }

        auto* windowMgr = Ui::GetWindowManager();
        auto w = windowMgr->FindByNumber(WindowClass::ride, ride.id.ToUnderlying());
        if (w != nullptr)
            w->onResize();
    }

    /**
     *
     *  rct2: 0x006664DF
     */
    void Ride::removePeeps()
    {
        // Find first station
        auto stationIndex = RideGetFirstValidStationStart(*this);

        // Get exit position and direction
        auto exitPosition = CoordsXYZD{ 0, 0, 0, kInvalidDirection };
        if (!stationIndex.IsNull())
        {
            auto location = getStation(stationIndex).exit.toCoordsXYZD();
            if (!location.isNull())
            {
                auto direction = DirectionReverse(location.direction);
                exitPosition = location;
                exitPosition.x += (DirectionOffsets[direction].x * 20) + kCoordsXYHalfTile;
                exitPosition.y += (DirectionOffsets[direction].y * 20) + kCoordsXYHalfTile;
                exitPosition.z += 2;

                // Reverse direction
                exitPosition.direction = DirectionReverse(exitPosition.direction);

                exitPosition.direction *= 8;
            }
        }

        // Place all the guests at exit
        for (auto peep : EntityList<Guest>())
        {
            if (peep->state == PeepState::queuingFront || peep->state == PeepState::enteringRide
                || peep->state == PeepState::leavingRide || peep->state == PeepState::onRide)
            {
                if (peep->currentRide != id)
                    continue;

                PeepDecrementNumRiders(peep);
                if (peep->state == PeepState::queuingFront && peep->rideSubState == PeepRideSubState::atEntrance)
                    peep->removeFromQueue();

                if (exitPosition.direction == kInvalidDirection)
                {
                    CoordsXYZ newLoc = { peep->nextLoc.toTileCentre(), peep->nextLoc.z };
                    if (peep->getNextIsSloped())
                        newLoc.z += kCoordsZStep;
                    newLoc.z++;
                    peep->moveTo(newLoc);
                }
                else
                {
                    peep->moveTo(exitPosition);
                    peep->orientation = exitPosition.direction;
                }

                peep->state = PeepState::falling;
                peep->switchToSpecialSprite(0);

                peep->happiness = std::min(peep->happiness, peep->happinessTarget) / 2;
                peep->happinessTarget = peep->happiness;
                peep->windowInvalidateFlags.set(PeepInvalidateFlag::stats);
            }
        }
        // Place all the staff at exit
        for (auto peep : EntityList<Staff>())
        {
            if (peep->state == PeepState::fixing || peep->state == PeepState::inspecting)
            {
                if (peep->currentRide != id)
                    continue;

                if (exitPosition.direction == kInvalidDirection)
                {
                    CoordsXYZ newLoc = { peep->nextLoc.toTileCentre(), peep->nextLoc.z };
                    if (peep->getNextIsSloped())
                        newLoc.z += kCoordsZStep;
                    newLoc.z++;
                    peep->moveTo(newLoc);
                }
                else
                {
                    peep->moveTo(exitPosition);
                    peep->orientation = exitPosition.direction;
                }

                peep->state = PeepState::falling;
                peep->switchToSpecialSprite(0);

                peep->windowInvalidateFlags.set(PeepInvalidateFlag::stats);
            }
        }
        numRiders = 0;
        slideInUse = 0;
        windowInvalidateFlags.set(RideInvalidateFlag::main);
    }

    void RideClearBlockedTiles(const Ride& ride)
    {
        auto& gameState = getGameState();
        for (TileCoordsXY tilePos = {}; tilePos.x < gameState.mapSize.x; ++tilePos.x)
        {
            for (tilePos.y = 0; tilePos.y < gameState.mapSize.y; ++tilePos.y)
            {
                for (auto* trackElement : TileElementsView<TrackElement>(tilePos.toCoordsXY()))
                {
                    if (trackElement->getRideIndex() != ride.id)
                        continue;

                    // Unblock footpath element that is at same position
                    auto* footpathElement = MapGetFootpathElement(
                        TileCoordsXYZ{ tilePos, trackElement->baseHeight }.toCoordsXYZ());

                    if (footpathElement == nullptr)
                        continue;

                    footpathElement->setIsBlockedByVehicle(false);
                }
            }
        }
    }

    /**
     * Gets the origin track element (sequence 0). Seems to do more than that though and even invalidates track.
     *  rct2: 0x006C683D
     * ax : x
     * bx : direction << 8, type
     * cx : y
     * dx : z
     * si : extra_params
     * di : output_element
     * bp : flags
     */
    std::optional<CoordsXYZ> GetTrackElementOriginAndApplyChanges(
        const CoordsXYZD& location, TrackElemType type, uint16_t extra_params, TileElement** output_element,
        TrackElementSetFlags flags)
    {
        // Find the relevant track piece, prefer sequence 0 (this ensures correct behaviour for diagonal track pieces)
        auto trackElement = MapGetTrackElementAtOfTypeSeq(location, type, 0);
        if (trackElement == nullptr)
        {
            trackElement = MapGetTrackElementAtOfType(location, type);
            if (trackElement == nullptr)
            {
                return std::nullopt;
            }
        }

        // Possibly z should be & 0xF8
        const auto& ted = GetTrackElementDescriptor(type);

        // Now find all the elements that belong to this track piece
        int32_t sequence = trackElement->getSequenceIndex();
        uint8_t mapDirection = trackElement->getDirection();
        if (sequence >= ted.sequenceData.numSequences)
            return std::nullopt;

        const auto& trackBlock = ted.sequenceData.sequences[sequence].clearance;

        CoordsXY offsets = { trackBlock.x, trackBlock.y };
        CoordsXY newCoords = location;
        newCoords += offsets.rotate(DirectionReverse(mapDirection));

        auto retCoordsXYZ = CoordsXYZ{ newCoords.x, newCoords.y, location.z - trackBlock.z };

        int32_t start_z = retCoordsXYZ.z;
        assert(ted.sequenceData.numSequences > 0);
        const auto block0 = ted.sequenceData.sequences[0].clearance;

        retCoordsXYZ.z += block0.z;
        for (int32_t i = 0; i < ted.sequenceData.numSequences; i++)
        {
            const auto& block = ted.sequenceData.sequences[i].clearance;
            CoordsXY cur = { retCoordsXYZ };
            offsets = { block.x, block.y };
            cur += offsets.rotate(mapDirection);
            int32_t cur_z = start_z + block.z;

            MapInvalidateTileFull(cur);

            trackElement = MapGetTrackElementAtOfTypeSeq({ cur, cur_z, static_cast<Direction>(location.direction) }, type, i);
            if (trackElement == nullptr)
            {
                return std::nullopt;
            }
            if (i == 0 && output_element != nullptr)
            {
                *output_element = reinterpret_cast<TileElement*>(trackElement);
            }
            if (flags.has(TrackElementSetFlag::highlightOff))
            {
                trackElement->setHighlight(false);
            }
            if (flags.has(TrackElementSetFlag::highlightOn))
            {
                trackElement->setHighlight(true);
            }
            if (flags.has(TrackElementSetFlag::colourScheme))
            {
                auto newScheme = static_cast<RideColourScheme>(extra_params & 0xFF);
                trackElement->setColourScheme(newScheme);

                if (_previousTrackPiece == retCoordsXYZ)
                {
                    _currentColourScheme = newScheme;
                }
            }
            if (flags.has(TrackElementSetFlag::seatRotation))
            {
                trackElement->setSeatRotation(static_cast<uint8_t>(extra_params & 0xFF));
            }
            if (flags.has(TrackElementSetFlag::cableLiftOn))
            {
                trackElement->setHasCableLift(true);
            }
            if (flags.has(TrackElementSetFlag::cableLiftOff))
            {
                trackElement->setHasCableLift(false);
            }
            if (flags.has(TrackElementSetFlag::brakeClosed))
            {
                trackElement->setBrakeClosed(extra_params != 0);
            }
            if (flags.has(TrackElementSetFlag::brakeBoosterSpeed))
            {
                trackElement->setBrakeBoosterSpeed(static_cast<uint8_t>(extra_params & 0xFF));
            }
        }
        return retCoordsXYZ;
    }

    static void WindowRideConstructionUpdateActiveElements()
    {
        auto intent = Intent(INTENT_ACTION_RIDE_CONSTRUCTION_UPDATE_ACTIVE_ELEMENTS);
        ContextBroadcastIntent(&intent);
    }

    /**
     *
     *  rct2: 0x006C96C0
     */
    void RideConstructionRemoveGhosts()
    {
        if (_currentTrackSelectionFlags.has(TrackSelectionFlag::entranceOrExit))
        {
            RideEntranceExitRemoveGhost();
            _currentTrackSelectionFlags.unset(TrackSelectionFlag::entranceOrExit);
        }
        if (_currentTrackSelectionFlags.has(TrackSelectionFlag::track))
        {
            auto intent = Intent(INTENT_ACTION_REMOVE_PROVISIONAL_TRACK_PIECE);
            ContextBroadcastIntent(&intent);
            _currentTrackSelectionFlags.unset(TrackSelectionFlag::track);
        }
    }

    /*
     *  rct2: 0x006C9627
     */
    void RideConstructionInvalidateCurrentTrack()
    {
        switch (_rideConstructionState)
        {
            case RideConstructionState::selected:
                GetTrackElementOriginAndApplyChanges(
                    { _currentTrackBegin, static_cast<Direction>(_currentTrackPieceDirection & 3) }, _currentTrackPieceType, 0,
                    nullptr, { TrackElementSetFlag::highlightOff });
                break;
            case RideConstructionState::mazeBuild:
            case RideConstructionState::mazeMove:
            case RideConstructionState::mazeFill:
            case RideConstructionState::front:
            case RideConstructionState::back:
                if (_currentTrackSelectionFlags.has(TrackSelectionFlag::arrow))
                {
                    MapInvalidateTileFull(_currentTrackBegin.toTileStart());
                }
                RideConstructionRemoveGhosts();
                break;
            case RideConstructionState::place:
            case RideConstructionState::entranceExit:
            default:
                if (_currentTrackSelectionFlags.has(TrackSelectionFlag::arrow))
                {
                    _currentTrackSelectionFlags.unset(TrackSelectionFlag::arrow);
                    gMapSelectFlags.unset(MapSelectFlag::enableArrow);
                }
                RideConstructionRemoveGhosts();
                break;
        }
    }

    /**
     *
     *  rct2: 0x006C9B19
     */
    static void ride_construction_reset_current_piece()
    {
        auto ride = GetRide(_currentRideIndex);
        if (ride == nullptr)
            return;

        const auto& rtd = ride->getRideTypeDescriptor();

        if (rtd.flags.has(RtdFlag::hasTrack) || ride->numStations == 0)
        {
            _currentlySelectedTrack = rtd.StartTrackPiece;
            _currentTrackPitchEnd = TrackPitch::none;
            _currentTrackRollEnd = TrackRoll::none;
            _currentTrackHasLiftHill = false;
            _currentTrackAlternative.clearAll();
            if (rtd.flags.has(RtdFlag::startConstructionInverted))
            {
                _currentTrackAlternative.set(AlternativeTrackFlag::inverted);
            }
            _previousTrackPitchEnd = TrackPitch::none;
            _previousTrackRollEnd = TrackRoll::none;
        }
        else
        {
            _currentlySelectedTrack = TrackElemType::none;
            _rideConstructionState = RideConstructionState::state0;
        }
    }

    /**
     *
     *  rct2: 0x006C9800
     */
    void RideConstructionSetDefaultNextPiece()
    {
        auto rideIndex = _currentRideIndex;
        auto ride = GetRide(rideIndex);
        if (ride == nullptr)
            return;

        const auto& rtd = ride->getRideTypeDescriptor();

        int32_t z, direction;
        TrackElemType trackType;
        TrackBeginEnd trackBeginEnd;
        CoordsXYE xyElement;
        TileElement* tileElement;
        _currentTrackPrice = kMoney64Undefined;

        const TrackElementDescriptor* ted;
        switch (_rideConstructionState)
        {
            case RideConstructionState::front:
            {
                direction = _currentTrackPieceDirection;
                if (!trackBlockGetPreviousFromZero(_currentTrackBegin, *ride, direction, &trackBeginEnd))
                {
                    ride_construction_reset_current_piece();
                    return;
                }
                tileElement = trackBeginEnd.begin_element;
                trackType = tileElement->asTrack()->getTrackType();

                if (!ride->getRideTypeDescriptor().flags.has(RtdFlag::hasTrack))
                {
                    ride_construction_reset_current_piece();
                    return;
                }

                // Set whether track is covered
                _currentTrackAlternative.unset(AlternativeTrackFlag::inverted);
                if (rtd.flags.has(RtdFlag::hasInvertedVariant))
                {
                    if (tileElement->asTrack()->isInverted())
                    {
                        _currentTrackAlternative.set(AlternativeTrackFlag::inverted);
                    }
                }

                ted = &GetTrackElementDescriptor(trackType);
                auto bank = ted->definition.rollEnd;
                auto slope = ted->definition.pitchEnd;

                // Set track curve
                _currentlySelectedTrack = ted->curveChain.next;

                // Set track banking
                if (rtd.flags.has(RtdFlag::hasInvertedVariant))
                {
                    if (bank == TrackRoll::upsideDown)
                    {
                        bank = TrackRoll::none;
                        _currentTrackAlternative.flip(AlternativeTrackFlag::inverted);
                    }
                }
                _currentTrackRollEnd = bank;
                _previousTrackRollEnd = bank;

                const auto& trackElement = tileElement->asTrack();

                // Set track slope and lift hill
                _currentTrackPitchEnd = slope;
                _previousTrackPitchEnd = slope;
                _currentTrackHasLiftHill = trackElement->hasChain()
                    && ((slope != TrackPitch::down25 && slope != TrackPitch::down60)
                        || getGameState().cheats.enableChainLiftOnAllTrack);

                if (trackTypeHasSpeedSetting(trackElement->getTrackType()))
                    _currentBrakeSpeed = trackElement->getBrakeBoosterSpeed();
                _currentColourScheme = static_cast<RideColourScheme>(trackElement->getColourScheme());
                _currentSeatRotationAngle = trackElement->getSeatRotation();

                _previousTrackPiece.x = trackBeginEnd.begin_x;
                _previousTrackPiece.y = trackBeginEnd.begin_y;
                _previousTrackPiece.z = trackElement->getBaseZ();
                break;
            }
            case RideConstructionState::back:
            {
                direction = DirectionReverse(_currentTrackPieceDirection);
                if (!trackBlockGetNextFromZero(_currentTrackBegin, *ride, direction, &xyElement, &z, &direction, false))
                {
                    ride_construction_reset_current_piece();
                    return;
                }
                tileElement = xyElement.element;
                trackType = tileElement->asTrack()->getTrackType();

                // Set whether track is covered
                _currentTrackAlternative.unset(AlternativeTrackFlag::inverted);
                if (rtd.flags.has(RtdFlag::hasInvertedVariant))
                {
                    if (tileElement->asTrack()->isInverted())
                    {
                        _currentTrackAlternative.set(AlternativeTrackFlag::inverted);
                    }
                }

                ted = &GetTrackElementDescriptor(trackType);
                auto bank = ted->definition.rollStart;
                auto slope = ted->definition.pitchStart;

                // Set track curve
                _currentlySelectedTrack = ted->curveChain.previous;

                // Set track banking
                if (rtd.flags.has(RtdFlag::hasInvertedVariant))
                {
                    if (bank == TrackRoll::upsideDown)
                    {
                        bank = TrackRoll::none;
                        _currentTrackAlternative.flip(AlternativeTrackFlag::inverted);
                    }
                }
                _currentTrackRollEnd = bank;
                _previousTrackRollEnd = bank;

                const auto& trackElement = tileElement->asTrack();

                // Set track slope and lift hill
                _currentTrackPitchEnd = slope;
                _previousTrackPitchEnd = slope;
                if (!getGameState().cheats.enableChainLiftOnAllTrack)
                {
                    _currentTrackHasLiftHill = trackElement->hasChain();
                }

                if (trackTypeHasSpeedSetting(trackElement->getTrackType()))
                    _currentBrakeSpeed = trackElement->getBrakeBoosterSpeed();
                _currentColourScheme = static_cast<RideColourScheme>(trackElement->getColourScheme());
                _currentSeatRotationAngle = trackElement->getSeatRotation();

                _previousTrackPiece.x = xyElement.x;
                _previousTrackPiece.y = xyElement.y;
                _previousTrackPiece.z = trackElement->getBaseZ();
                break;
            }
            default:
                break;
        }
    }

    /**
     *
     *  rct2: 0x006C9296
     */
    void RideSelectNextSection()
    {
        if (_rideConstructionState == RideConstructionState::selected)
        {
            RideConstructionInvalidateCurrentTrack();
            int32_t direction = _currentTrackPieceDirection;
            auto type = _currentTrackPieceType;
            TileElement* tileElement;
            auto newCoords = GetTrackElementOriginAndApplyChanges(
                { _currentTrackBegin, static_cast<Direction>(direction & 3) }, type, 0, &tileElement, {});
            if (!newCoords.has_value())
            {
                _rideConstructionState = RideConstructionState::state0;
                WindowRideConstructionUpdateActiveElements();
                return;
            }

            CoordsXYE inputElement, outputElement;
            inputElement.x = newCoords->x;
            inputElement.y = newCoords->y;
            inputElement.element = tileElement;
            if (trackBlockGetNext(&inputElement, &outputElement, &newCoords->z, &direction))
            {
                newCoords->x = outputElement.x;
                newCoords->y = outputElement.y;
                tileElement = outputElement.element;
                _currentTrackBegin = *newCoords;
                _currentTrackPieceDirection = tileElement->getDirection();
                _currentTrackPieceType = tileElement->asTrack()->getTrackType();
                _currentTrackSelectionFlags.clearAll();
                WindowRideConstructionUpdateActiveElements();
            }
            else
            {
                _rideConstructionState = RideConstructionState::front;
                _currentTrackBegin = { outputElement, newCoords->z };
                _currentTrackPieceDirection = direction;
                _currentTrackPieceType = tileElement->asTrack()->getTrackType();
                _currentTrackSelectionFlags.clearAll();
                RideConstructionSetDefaultNextPiece();
                WindowRideConstructionUpdateActiveElements();
            }
        }
        else if (_rideConstructionState == RideConstructionState::back)
        {
            gMapSelectFlags.unset(MapSelectFlag::enableArrow);

            if (RideSelectForwardsFromBack())
            {
                WindowRideConstructionUpdateActiveElements();
            }
        }
    }

    /**
     *
     *  rct2: 0x006C93B8
     */
    void RideSelectPreviousSection()
    {
        if (_rideConstructionState == RideConstructionState::selected)
        {
            RideConstructionInvalidateCurrentTrack();
            int32_t direction = _currentTrackPieceDirection;
            auto type = _currentTrackPieceType;
            TileElement* tileElement;
            auto newCoords = GetTrackElementOriginAndApplyChanges(
                { _currentTrackBegin, static_cast<Direction>(direction & 3) }, type, 0, &tileElement, {});
            if (newCoords == std::nullopt)
            {
                _rideConstructionState = RideConstructionState::state0;
                WindowRideConstructionUpdateActiveElements();
                return;
            }

            TrackBeginEnd trackBeginEnd;
            if (trackBlockGetPrevious({ *newCoords, tileElement }, &trackBeginEnd))
            {
                _currentTrackBegin.x = trackBeginEnd.begin_x;
                _currentTrackBegin.y = trackBeginEnd.begin_y;
                _currentTrackBegin.z = trackBeginEnd.begin_z;
                _currentTrackPieceDirection = trackBeginEnd.begin_direction;
                _currentTrackPieceType = trackBeginEnd.begin_element->asTrack()->getTrackType();
                _currentTrackSelectionFlags.clearAll();
                WindowRideConstructionUpdateActiveElements();
            }
            else
            {
                _rideConstructionState = RideConstructionState::back;
                _currentTrackBegin.x = trackBeginEnd.end_x;
                _currentTrackBegin.y = trackBeginEnd.end_y;
                _currentTrackBegin.z = trackBeginEnd.begin_z;
                _currentTrackPieceDirection = trackBeginEnd.end_direction;
                _currentTrackPieceType = tileElement->asTrack()->getTrackType();
                _currentTrackSelectionFlags.clearAll();
                RideConstructionSetDefaultNextPiece();
                WindowRideConstructionUpdateActiveElements();
            }
        }
        else if (_rideConstructionState == RideConstructionState::front)
        {
            gMapSelectFlags.unset(MapSelectFlag::enableArrow);

            if (RideSelectBackwardsFromFront())
            {
                WindowRideConstructionUpdateActiveElements();
            }
        }
    }

    /**
     *
     *  rct2: 0x006CC2CA
     */
    static bool ride_modify_entrance_or_exit(const CoordsXYE& tileElement)
    {
        if (tileElement.element == nullptr)
            return false;

        auto entranceElement = tileElement.element->asEntrance();
        if (entranceElement == nullptr)
            return false;

        auto rideIndex = entranceElement->getRideIndex();
        auto ride = GetRide(rideIndex);
        if (ride == nullptr)
            return false;

        auto entranceType = entranceElement->getEntranceType();
        if (entranceType != EntranceType::rideEntrance && entranceType != EntranceType::rideExit)
            return false;

        auto stationIndex = entranceElement->getStationIndex();

        // Get or create construction window for ride
        auto* windowMgr = Ui::GetWindowManager();
        auto constructionWindow = windowMgr->FindByClass(WindowClass::rideConstruction);
        if (constructionWindow == nullptr)
        {
            if (!RideInitialiseConstructionWindow(*ride))
                return false;

            constructionWindow = windowMgr->FindByClass(WindowClass::rideConstruction);
            if (constructionWindow == nullptr)
                return false;
        }

        RideConstructionInvalidateCurrentTrack();
        if (_rideConstructionState != RideConstructionState::entranceExit || !isToolActive(WindowClass::rideConstruction))
        {
            // Replace entrance / exit
            ToolSet(
                *constructionWindow,
                entranceType == EntranceType::rideEntrance ? WC_RIDE_CONSTRUCTION__WIDX_ENTRANCE
                                                           : WC_RIDE_CONSTRUCTION__WIDX_EXIT,
                Tool::crosshair);
            gRideEntranceExitPlaceType = entranceType;
            gRideEntranceExitPlaceRideIndex = rideIndex;
            gRideEntranceExitPlaceStationIndex = stationIndex;
            gInputFlags.set(InputFlag::allowRightMouseRemoval);
            if (_rideConstructionState != RideConstructionState::entranceExit)
            {
                gRideEntranceExitPlacePreviousRideConstructionState = _rideConstructionState;
                _rideConstructionState = RideConstructionState::entranceExit;
            }

            WindowRideConstructionUpdateActiveElements();
            gMapSelectFlags.unset(MapSelectFlag::enableConstruct);
        }
        else
        {
            // Remove entrance / exit
            auto rideEntranceExitRemove = GameActions::RideEntranceExitRemoveAction(
                { tileElement.x, tileElement.y }, rideIndex, stationIndex, entranceType == EntranceType::rideExit);

            rideEntranceExitRemove.SetCallback([=](const GameActions::GameAction* ga, const GameActions::Result* result) {
                gRideEntranceExitPlaceType = entranceType;
                windowMgr->InvalidateByClass(WindowClass::rideConstruction);

                auto newToolWidgetIndex = (entranceType == EntranceType::rideEntrance) ? WC_RIDE_CONSTRUCTION__WIDX_ENTRANCE
                                                                                       : WC_RIDE_CONSTRUCTION__WIDX_EXIT;

                ToolCancel();
                ToolSet(*constructionWindow, newToolWidgetIndex, Tool::crosshair);
            });

            GameActions::Execute(&rideEntranceExitRemove, getGameState());
        }

        windowMgr->InvalidateByClass(WindowClass::rideConstruction);
        return true;
    }

    /**
     *
     *  rct2: 0x006CC287
     */
    static bool ride_modify_maze(const CoordsXYE& tileElement)
    {
        if (tileElement.element != nullptr)
        {
            auto trackElement = tileElement.element->asTrack();
            if (trackElement != nullptr)
            {
                _currentRideIndex = trackElement->getRideIndex();
                _rideConstructionState = RideConstructionState::mazeBuild;
                _currentTrackBegin.x = tileElement.x;
                _currentTrackBegin.y = tileElement.y;
                _currentTrackBegin.z = trackElement->getBaseZ();
                _currentTrackSelectionFlags.clearAll();
                _rideConstructionNextArrowPulse = 0;
                gMapSelectFlags.unset(MapSelectFlag::enableArrow);

                auto intent = Intent(INTENT_ACTION_UPDATE_MAZE_CONSTRUCTION);
                ContextBroadcastIntent(&intent);
                return true;
            }
        }
        return false;
    }

    /**
     *
     *  rct2: 0x006CC056
     */
    bool RideModify(const CoordsXYE& input)
    {
        auto tileElement = input;
        if (tileElement.element == nullptr)
            return false;

        auto rideIndex = tileElement.element->getRideIndex();
        auto ride = GetRide(rideIndex);
        if (ride == nullptr)
        {
            return false;
        }

        auto rideEntry = ride->getRideEntry();
        if (rideEntry == nullptr || !ride_check_if_construction_allowed(*ride))
            return false;

        if (ride->flags.has(RideFlag::indestructible) && !getGameState().cheats.makeAllDestructible)
        {
            Formatter ft;
            ride->formatNameTo(ft);
            ContextShowError(
                STR_CANT_START_CONSTRUCTION_ON, STR_LOCAL_AUTHORITY_FORBIDS_DEMOLITION_OR_MODIFICATIONS_TO_THIS_RIDE, ft);
            return false;
        }

        // Stop the ride again to clear all vehicles and peeps (compatible with network games)
        if (ride->status != RideStatus::simulating)
        {
            auto gameAction = GameActions::RideSetStatusAction(ride->id, RideStatus::closed);
            GameActions::Execute(&gameAction, getGameState());
        }

        // Check if element is a station entrance or exit
        if (tileElement.element->getType() == TileElementType::entrance)
            return ride_modify_entrance_or_exit(tileElement);

        if (tileElement.element->getType() != TileElementType::track)
            return false;

        if (ride->getRideTypeDescriptor().flags.has(RtdFlag::cannotHaveGaps))
        {
            CoordsXYE endOfTrackElement{};
            if (findTrackGap(*ride, tileElement, &endOfTrackElement))
                tileElement = endOfTrackElement;
        }

        const auto tileCoords = CoordsXYZ{ tileElement, tileElement.element->getBaseZ() };
        const auto direction = tileElement.element->getDirection();
        const auto type = tileElement.element->asTrack()->getTrackType();

        ride_create_or_find_construction_window(rideIndex);

        const auto& rtd = ride->getRideTypeDescriptor();
        if (rtd.specialType == RtdSpecialType::maze)
        {
            return ride_modify_maze(tileElement);
        }

        auto newCoords = GetTrackElementOriginAndApplyChanges({ tileCoords, direction }, type, 0, nullptr, {});
        if (!newCoords.has_value())
            return false;

        _currentRideIndex = rideIndex;
        _rideConstructionState = RideConstructionState::selected;
        _currentTrackBegin = newCoords.value();
        _currentTrackPieceDirection = direction;
        _currentTrackPieceType = type;
        _currentTrackSelectionFlags.clearAll();
        _rideConstructionNextArrowPulse = 0;
        gMapSelectFlags.unset(MapSelectFlag::enableArrow);

        if (!ride->getRideTypeDescriptor().flags.has(RtdFlag::hasTrack))
        {
            WindowRideConstructionUpdateActiveElements();
            return true;
        }

        RideSelectNextSection();
        if (_rideConstructionState == RideConstructionState::front)
        {
            WindowRideConstructionUpdateActiveElements();
            return true;
        }

        _rideConstructionState = RideConstructionState::selected;
        _currentTrackBegin = *newCoords;
        _currentTrackPieceDirection = direction;
        _currentTrackPieceType = type;
        _currentTrackSelectionFlags.clearAll();

        RideSelectPreviousSection();

        if (_rideConstructionState != RideConstructionState::back)
        {
            _rideConstructionState = RideConstructionState::selected;
            _currentTrackBegin = *newCoords;
            _currentTrackPieceDirection = direction;
            _currentTrackPieceType = type;
            _currentTrackSelectionFlags.clearAll();
        }

        WindowRideConstructionUpdateActiveElements();
        return true;
    }

    /**
     *
     *  rct2: 0x006CC3FB
     */
    int32_t RideInitialiseConstructionWindow(Ride& ride)
    {
        WindowBase* w;

        ToolCancel();

        if (!ride_check_if_construction_allowed(ride))
            return 0;

        RideClearForConstruction(ride);
        ride.removePeeps();

        w = ride_create_or_find_construction_window(ride.id);

        ToolSet(*w, WC_RIDE_CONSTRUCTION__WIDX_CONSTRUCT, Tool::crosshair);
        gInputFlags.set(InputFlag::allowRightMouseRemoval);

        _currentlySelectedTrack = ride.getRideTypeDescriptor().StartTrackPiece;
        _currentTrackPitchEnd = TrackPitch::none;
        _currentTrackRollEnd = TrackRoll::none;
        _currentTrackHasLiftHill = false;
        _currentTrackAlternative.clearAll();

        if (ride.getRideTypeDescriptor().flags.has(RtdFlag::startConstructionInverted))
            _currentTrackAlternative.set(AlternativeTrackFlag::inverted);

        _previousTrackRollEnd = TrackRoll::none;
        _previousTrackPitchEnd = TrackPitch::none;

        _currentTrackPieceDirection = 0;
        _rideConstructionState = RideConstructionState::place;
        _currentTrackSelectionFlags.clearAll();

        WindowRideConstructionUpdateActiveElements();
        return 1;
    }

    /**
     *
     *  rct2: 0x006CB7FB
     */
    money64 RideGetRefundPrice(const Ride& ride)
    {
        CoordsXYE trackElement;
        money64 cost = 0;

        if (!RideTryGetOriginElement(ride, &trackElement))
        {
            return 0; // Ride has no track to refund
        }

        // Find the start in case it is not a complete circuit
        RideGetStartOfTrack(&trackElement);

        uint8_t direction = trackElement.element->getDirection();

        // Used in the following loop to know when we have
        // completed all of the elements and are back at the
        // start.
        TileElement* initial_map = trackElement.element;
        CoordsXYE slowIt = trackElement;
        bool moveSlowIt = true;

        do
        {
            auto trackRemoveAction = GameActions::TrackRemoveAction(
                trackElement.element->asTrack()->getTrackType(), trackElement.element->asTrack()->getSequenceIndex(),
                { trackElement.x, trackElement.y, trackElement.element->getBaseZ(), direction });
            trackRemoveAction.SetFlags(CommandFlag::allowDuringPaused);

            auto res = GameActions::Query(&trackRemoveAction, getGameState());

            cost += res.cost;

            if (!trackBlockGetNext(&trackElement, &trackElement, nullptr, nullptr))
            {
                break;
            }

            moveSlowIt = !moveSlowIt;
            if (moveSlowIt)
            {
                if (!trackBlockGetNext(&slowIt, &slowIt, nullptr, nullptr) || slowIt.element == trackElement.element)
                {
                    break;
                }
            }

            direction = trackElement.element->getDirection();

        } while (trackElement.element != initial_map);

        return cost;
    }

    money64 SetOperatingSetting(RideId rideId, GameActions::RideSetSetting setting, uint8_t value)
    {
        auto rideSetSetting = GameActions::RideSetSettingAction(rideId, setting, value);
        auto res = GameActions::Execute(&rideSetSetting, getGameState());
        return res.error == GameActions::Status::ok ? 0 : kMoney64Undefined;
    }

    money64 SetOperatingSettingNested(RideId rideId, GameActions::RideSetSetting setting, uint8_t value, CommandFlags flags)
    {
        auto rideSetSetting = GameActions::RideSetSettingAction(rideId, setting, value);
        rideSetSetting.SetFlags(flags);

        auto& gameState = getGameState();
        auto res = flags.has(CommandFlag::apply) ? GameActions::ExecuteNested(&rideSetSetting, gameState)
                                                 : GameActions::QueryNested(&rideSetSetting, gameState);
        return res.error == GameActions::Status::ok ? 0 : kMoney64Undefined;
    }

    /**
     *
     *  rct2: 0x006CB945
     */
    void Ride::validateStations()
    {
        const auto& rtd = getRideTypeDescriptor();
        if (rtd.specialType != RtdSpecialType::maze)
        {
            // find the stations of the ride to begin stepping over track elements from
            for (const auto& station : stations)
            {
                if (station.start.isNull())
                    continue;

                CoordsXYZ location = station.getStart();
                uint8_t direction = kInvalidDirection;

                bool specialTrack = false;
                TileElement* tileElement = nullptr;
                while (true)
                {
                    // search backwards for the previous station TrackElement (only if the first station TrackElement is found)
                    if (direction != kInvalidDirection)
                    {
                        location.x -= CoordsDirectionDelta[direction].x;
                        location.y -= CoordsDirectionDelta[direction].y;
                    }
                    tileElement = MapGetFirstElementAt(location);
                    if (tileElement == nullptr)
                        break;

                    // find the target TrackElement on the tile it's supposed to appear on
                    bool trackFound = false;
                    do
                    {
                        if (tileElement->getBaseZ() != location.z)
                            continue;
                        if (tileElement->getType() != TileElementType::track)
                            continue;
                        if (tileElement->asTrack()->getRideIndex() != id)
                            continue;
                        if (tileElement->asTrack()->getSequenceIndex() != 0)
                            continue;

                        const auto& ted = GetTrackElementDescriptor(tileElement->asTrack()->getTrackType());
                        // keep searching for a station piece (coaster station, tower ride base, shops, and flat ride base)
                        if (!ted.sequenceData.sequences[0].flags.has(SequenceFlag::trackOrigin))
                            continue;

                        trackFound = true;
                        break;
                    } while (!(tileElement++)->isLastForTile());

                    if (!trackFound)
                    {
                        break;
                    }

                    // The direction of the station shouldn't change. If it did, then we're touching an orthogonal station or
                    // the back of another station.
                    const uint8_t curDirection = tileElement->getDirection();
                    if (direction != kInvalidDirection && curDirection != direction)
                        break;
                    direction = curDirection;

                    // update the StationIndex, get the TrackElement's rotation
                    tileElement->asTrack()->setStationIndex(getStationIndex(&station));

                    // In the future this could look at the TED and see if the station has a sequence longer than 1
                    // tower ride, flat ride, shop
                    if (getRideTypeDescriptor().flags.has(RtdFlag::hasSinglePieceStation))
                    {
                        // if the track has multiple sequences, stop looking for the next one.
                        specialTrack = true;
                        break;
                    }
                }

                // if the track piece is not a tower ride, flat ride, or shop, continue to the next StationIndex
                if (!specialTrack)
                {
                    continue;
                }
                // update all the blocks with StationIndex
                const auto& ted = GetTrackElementDescriptor(tileElement->asTrack()->getTrackType());
                for (uint8_t i = 0; i < ted.sequenceData.numSequences; i++)
                {
                    const auto& block = ted.sequenceData.sequences[i].clearance;
                    CoordsXYZ blockLocation = location + CoordsXYZ{ CoordsXY{ block.x, block.y }.rotate(direction), 0 };

                    bool trackFound = false;
                    tileElement = MapGetFirstElementAt(blockLocation);
                    if (tileElement == nullptr)
                        break;
                    // find the target TrackElement on the tile it's supposed to appear on
                    do
                    {
                        if (blockLocation.z != tileElement->getBaseZ())
                            continue;
                        if (tileElement->getType() != TileElementType::track)
                            continue;

                        const auto& ted2 = GetTrackElementDescriptor(tileElement->asTrack()->getTrackType());
                        if (!ted2.sequenceData.sequences[0].flags.has(SequenceFlag::trackOrigin))
                            continue;

                        trackFound = true;
                        break;
                    } while (!(tileElement++)->isLastForTile());

                    if (!trackFound)
                    {
                        // Critical error! Stop trying to find the next sequence to set StationIndex.
                        break;
                    }

                    tileElement->asTrack()->setStationIndex(getStationIndex(&station));
                }
            }
        }
        // determine what entrances and exits exist
        sfl::static_vector<TileCoordsXYZD, kMaxStationLocations> locations;
        for (auto& station : stations)
        {
            if (!station.entrance.isNull())
            {
                locations.push_back(station.entrance);
                station.entrance.setNull();
            }

            if (!station.exit.isNull())
            {
                locations.push_back(station.exit);
                station.exit.setNull();
            }
        }

        auto locationListIter = locations.cbegin();
        for (const TileCoordsXYZD& locationCoords : locations)
        {
            auto locationList = ++locationListIter;
            // determine if there's another ride entrance at this location later in the array
            // if there is, skip it. The last ride entrance in the array at the location is not skipped
            bool duplicateLocation = false;
            while (locationList != locations.cend())
            {
                const TileCoordsXYZD& locationCoords2 = *locationList++;
                if (locationCoords.x == locationCoords2.x && locationCoords.y == locationCoords2.y
                    && locationCoords.z == locationCoords2.z)
                {
                    duplicateLocation = true;
                    break;
                }
            }

            if (duplicateLocation)
            {
                // if it's a duplicate continue to the next ride entrance
                continue;
            }
            // if it's not a duplicate location
            CoordsXY location = locationCoords.toCoordsXY();

            TileElement* tileElement = MapGetFirstElementAt(location);
            if (tileElement == nullptr)
                continue;
            do
            {
                if (tileElement->getType() != TileElementType::entrance)
                    continue;
                if (tileElement->baseHeight != locationCoords.z)
                    continue;
                if (tileElement->asEntrance()->getRideIndex() != id)
                    continue;
                // if it's a park entrance continue to the next tile element
                if (tileElement->asEntrance()->getEntranceType() > EntranceType::rideExit)
                    continue;

                // find the station that's connected to this ride entrance
                CoordsXY nextLocation = location;
                nextLocation.x += CoordsDirectionDelta[tileElement->getDirection()].x;
                nextLocation.y += CoordsDirectionDelta[tileElement->getDirection()].y;

                // if there's no connected station, remove the ride entrance (see below)
                bool shouldRemove = true;
                TileElement* trackElement = MapGetFirstElementAt(nextLocation);
                if (trackElement == nullptr)
                    continue;
                do
                {
                    if (trackElement->getType() != TileElementType::track)
                        continue;
                    if (trackElement->asTrack()->getRideIndex() != id)
                        continue;
                    if (trackElement->baseHeight != tileElement->baseHeight)
                        continue;

                    auto trackType = trackElement->asTrack()->getTrackType();

                    // get the StationIndex for the station
                    StationIndex stationId = StationIndex::FromUnderlying(0);
                    if (trackType != TrackElemType::maze)
                    {
                        uint8_t trackSequence = trackElement->asTrack()->getSequenceIndex();

                        // determine where the ride entrance is relative to the station track
                        Direction direction = (tileElement->getDirection() - DirectionReverse(trackElement->getDirection()))
                            & 3;

                        // if the ride entrance is not on a valid side, remove it
                        const auto& ted = GetTrackElementDescriptor(trackType);
                        auto connectionSides = ted.sequenceData.sequences[trackSequence].getEntranceConnectionSides();
                        if (!(connectionSides & (1 << direction)))
                        {
                            continue;
                        }

                        stationId = trackElement->asTrack()->getStationIndex();
                    }

                    auto& station = getStation(stationId);
                    if (tileElement->asEntrance()->getEntranceType() == EntranceType::rideExit)
                    {
                        // if the location is already set for this station, big problem!
                        if (!station.exit.isNull())
                            break;
                        // set the station's exit location to this one
                        CoordsXYZD loc = { location, station.getBaseZ(), tileElement->getDirection() };
                        station.exit = TileCoordsXYZD{ loc };
                    }
                    else
                    {
                        // if the location is already set for this station, big problem!
                        if (!station.entrance.isNull())
                            break;
                        // set the station's entrance location to this one
                        CoordsXYZD loc = { location, station.getBaseZ(), tileElement->getDirection() };
                        station.entrance = TileCoordsXYZD{ loc };
                    }
                    // set the entrance's StationIndex as this station
                    tileElement->asEntrance()->setStationIndex(stationId);
                    shouldRemove = false;
                } while (!(trackElement++)->isLastForTile());

                // remove the ride entrance and clean up if necessary
                if (shouldRemove)
                {
                    FootpathQueueChainReset();
                    MazeEntranceHedgeReplacement({ location, tileElement });
                    FootpathRemoveEdgesAt(location, tileElement);
                    FootpathUpdateQueueChains();
                    MapInvalidateTileFull(location);
                    TileElementRemove(tileElement);
                    tileElement--;
                }
            } while (!(tileElement++)->isLastForTile());
        }
    }

    bool RideSelectBackwardsFromFront()
    {
        auto ride = GetRide(_currentRideIndex);
        if (ride != nullptr)
        {
            RideConstructionInvalidateCurrentTrack();
            TrackBeginEnd trackBeginEnd;
            if (trackBlockGetPreviousFromZero(_currentTrackBegin, *ride, _currentTrackPieceDirection, &trackBeginEnd))
            {
                _rideConstructionState = RideConstructionState::selected;
                _currentTrackBegin.x = trackBeginEnd.begin_x;
                _currentTrackBegin.y = trackBeginEnd.begin_y;
                _currentTrackBegin.z = trackBeginEnd.begin_z;
                _currentTrackPieceDirection = trackBeginEnd.begin_direction;
                _currentTrackPieceType = trackBeginEnd.begin_element->asTrack()->getTrackType();
                _currentTrackSelectionFlags.clearAll();
                return true;
            }
        }
        return false;
    }

    bool RideSelectForwardsFromBack()
    {
        auto ride = GetRide(_currentRideIndex);
        if (ride != nullptr)
        {
            RideConstructionInvalidateCurrentTrack();

            int32_t z = _currentTrackBegin.z;
            int32_t direction = DirectionReverse(_currentTrackPieceDirection);
            CoordsXYE next_track;
            if (trackBlockGetNextFromZero(_currentTrackBegin, *ride, direction, &next_track, &z, &direction, false))
            {
                _rideConstructionState = RideConstructionState::selected;
                _currentTrackBegin.x = next_track.x;
                _currentTrackBegin.y = next_track.y;
                _currentTrackBegin.z = z;
                _currentTrackPieceDirection = next_track.element->getDirection();
                _currentTrackPieceType = next_track.element->asTrack()->getTrackType();
                _currentTrackSelectionFlags.clearAll();
                return true;
            }
        }
        return false;
    }

    /**
     *
     *  rct2: 0x006B58EF
     */
    ResultWithMessage RideAreAllPossibleEntrancesAndExitsBuilt(const Ride& ride)
    {
        if (ride.getRideTypeDescriptor().flags.has(RtdFlag::isShopOrFacility))
            return { true };

        for (auto& station : ride.getStations())
        {
            if (station.start.isNull())
            {
                continue;
            }
            if (station.entrance.isNull())
            {
                return { false, STR_ENTRANCE_NOT_YET_BUILT };
            }
            if (station.exit.isNull())
            {
                return { false, STR_EXIT_NOT_YET_BUILT };
            }
        }
        return { true };
    }

    TrackDrawerDescriptor getCurrentTrackDrawerDescriptor(const RideTypeDescriptor& rtd)
    {
        const bool isInverted = _currentTrackAlternative.has(AlternativeTrackFlag::inverted);
        return getTrackDrawerDescriptor(rtd, isInverted);
    }

    TrackDrawerEntry getCurrentTrackDrawerEntry(const RideTypeDescriptor& rtd)
    {
        const bool isInverted = _currentTrackAlternative.has(AlternativeTrackFlag::inverted);
        const bool isCovered = _currentTrackAlternative.has(AlternativeTrackFlag::alternativePieces);
        return getTrackDrawerEntry(rtd, isInverted, isCovered);
    }

    TrackElemType GetTrackTypeFromCurve(
        TrackCurve curve, bool startsDiagonal, TrackPitch startSlope, TrackPitch endSlope, TrackRoll startBank,
        TrackRoll endBank)
    {
        for (const auto& trackDescriptor : kNextSelectedPiece)
        {
            if (trackDescriptor.trackCurve != curve)
                continue;
            if (trackDescriptor.startsDiagonally != startsDiagonal)
                continue;
            if (trackDescriptor.slopeStart != startSlope)
                continue;
            if (trackDescriptor.slopeEnd != endSlope)
                continue;
            if (trackDescriptor.rollStart != startBank)
                continue;
            if (trackDescriptor.rollEnd != endBank)
                continue;

            return trackDescriptor.trackElement;
        }

        return TrackElemType::none;
    }
} // namespace OpenRCT2
